param([Parameter(Mandatory=$true)][string]$PortName)
$ErrorActionPreference="Stop"

$cases=@(
    @{Command="SHOW 1234";Reply="OK";Display="1234"},
    @{Command="SHOW 0042";Reply="OK";Display="0042"},
    @{Command="SHOW ABCD";Reply="ERR";Display="0042"}
)

$port=[IO.Ports.SerialPort]::new($PortName,9600,"None",8,"One")
$port.ReadTimeout=3000
$port.WriteTimeout=3000
try{
    $port.Open()
    Start-Sleep -Milliseconds 700
    $port.DiscardInBuffer()
    foreach($case in $cases){
        Write-Host "TX $($case.Command)"
        $port.WriteLine($case.Command)
        try{
            $response=$port.ReadLine().TrimEnd([char]13)
        }catch [TimeoutException]{
            throw "等待$($case.Command)的回覆逾時。請確認PIC已燒錄HC05_Show專案。"
        }
        Write-Host "RX $response，顯示器預期為$($case.Display)"
        if($response -cne $case.Reply){
            throw "預期收到$($case.Reply)，實際收到$response。"
        }
        Start-Sleep -Milliseconds 1500
    }
    Write-Host "PASS：三筆UART回覆都正確。請核對顯示器實際數字。"
}finally{
    $port.Dispose()
}
