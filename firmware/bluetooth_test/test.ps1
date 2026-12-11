param([Parameter(Mandatory=$true)][string]$PortName,[switch]$Loopback,[switch]$LinkOnly,[string]$ReplyPortName)
$ErrorActionPreference="Stop"
if($ReplyPortName -and ($Loopback -or $LinkOnly -or $ReplyPortName -eq $PortName)){
    throw "-ReplyPortName需要不同的接收COM埠，請獨立使用。"
}
if($LinkOnly -and $Loopback){throw "請分別使用-LinkOnly及-Loopback。"}
if($LinkOnly){
    $device=Get-PnpDevice -Class Ports -PresentOnly |
        Where-Object {$_.FriendlyName -like "*($PortName)" -and $_.InstanceId -like 'BTHENUM\*'}
    if(!$device){throw "找不到對應的藍牙序列埠，請確認$PortName。"}
    $addr=($device | Get-PnpDeviceProperty -KeyName DEVPKEY_Bluetooth_DeviceAddress).Data
    if($addr -notmatch '^[0-9A-F]{12}$' -or $addr -eq '000000000000'){
        throw "查不到裝置位址，請選擇藍牙傳出埠。"
    }
    $address=[Convert]::ToUInt64($addr,16)
    if(!('Hc05Link' -as [type])){
        Add-Type -TypeDefinition @'
using System;
using System.Runtime.InteropServices;
public static class Hc05Link{
    [StructLayout(LayoutKind.Sequential,CharSet=CharSet.Unicode)]
    struct Device{
        public uint size;
        public ulong address;
        public uint deviceClass;
        public int connected,remembered,authenticated;
        public long seen1,seen2,used1,used2;
        [MarshalAs(UnmanagedType.ByValTStr,SizeConst=248)] public string name;
    }
    [DllImport("bthprops.cpl")]
    static extern uint BluetoothGetDeviceInfo(IntPtr radio,ref Device info);
    public static bool Connected(ulong address){
        Device info=new Device();
        info.size=(uint)Marshal.SizeOf(typeof(Device));
        info.address=address;
        uint status=BluetoothGetDeviceInfo(IntPtr.Zero,ref info);
        if(status!=0)throw new System.ComponentModel.Win32Exception((int)status);
        return info.connected!=0;
    }
}
'@
    }
}
$port=[System.IO.Ports.SerialPort]::new($PortName,9600,"None",8,"One")
$port.ReadTimeout=150
$port.WriteTimeout=3000
$receiver=$port
try{
    try{
        $port.Open()
    }catch [System.UnauthorizedAccessException]{
        throw "無法開啟$PortName。請先在原視窗關閉占用此埠的程式或執行`$port.Close()。"
    }
    Write-Host "$PortName 已開啟"
    if($LinkOnly){
        Write-Host "僅檢查藍牙，12秒內不傳送資料。"
        $count=0
        for($i=1;$i -le 12;$i++){
            Start-Sleep -Seconds 1
            if([Hc05Link]::Connected($address)){
                $count++
                Write-Host "$i s  Connected"
            }else{
                Write-Host "$i s  Disconnected"
            }
        }
        Write-Host "已連線次數 $count/12，即將關閉$PortName。"
        return
    }
    if($ReplyPortName){
        $receiver=[System.IO.Ports.SerialPort]::new($ReplyPortName,9600,"None",8,"One")
        $receiver.ReadTimeout=150
        $receiver.Open()
        Write-Host "從$PortName 傳送，由$ReplyPortName 接收。"
    }
    Start-Sleep -Milliseconds 600
    $receiver.DiscardInBuffer()
    $messages="PING","PINK","PING"
    for($i=0;$i -lt $messages.Count;$i++){
        if($i -gt 0){Start-Sleep -Milliseconds 500}
        $message=$messages[$i]
        $expected=if($Loopback){$message}elseif($message -eq "PING"){"PONG"}else{"ERR"}
        $port.WriteLine($message)
        Write-Host "TX $message"
        $bytes=[System.Collections.Generic.List[byte]]::new()
        $timer=[System.Diagnostics.Stopwatch]::StartNew()
        while($timer.ElapsedMilliseconds -lt 3000 -and $bytes.Count -lt 64){
            try{
                $b=$receiver.ReadByte()
            }catch [System.TimeoutException]{
                continue
            }
            if($b -lt 0){break}
            $bytes.Add($b)
            if($b -eq 10){break}
        }
        if(!$bytes.Count){
            throw "RX 0 bytes：未收到回傳。請檢查供電、接線及所選測試模式。"
        }
        $raw=$bytes.ToArray()
        $hex=[BitConverter]::ToString($raw)
        if($raw[-1] -ne 10){
            throw "RX $hex：收到資料但缺少換行(0A)，請確認UART速率和訊號。"
        }
        $response=[Text.Encoding]::ASCII.GetString($raw).TrimEnd([char[]]@(13,10))
        if($response -cne $expected){
            if(!$Loopback -and $response -ceq $message){
                throw "RX $message：收到原字串，請檢查短接線。若正在做迴路測試，請加上-Loopback。"
            }
            throw "RX $hex：回覆與預期的$expected 不符。"
        }
        Write-Host "RX $response ($hex)"
    }
    if($Loopback){Write-Host "PASS：迴路回傳成功，尚未驗證PIC。"}
    else{Write-Host "PASS：PIC三次回覆都正確。"}
}finally{
    try{$port.Dispose()}finally{
        if($receiver -ne $port){$receiver.Dispose()}
    }
}
