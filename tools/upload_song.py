"""Send translated JSON to the PIC BLUETOOTH menu, using block acknowledgements."""
import argparse
import binascii
from pathlib import Path
from game_preview import load_events

def payload(path):
    events = load_events(path)
    data = b''.join(d.to_bytes(2,'big') + bytes((c,n)) for d,c,n in events)
    if len(data)>65532:
        raise ValueError('Song exceeds 65532 bytes')
    return data

def header(name, data):
    encoded = name.encode('ascii')
    if not 1 <= len(encoded) <= 15 or any(x<32 or x>126 for x in encoded):
        raise ValueError('Use 1..15 printable ASCII characters for the name')
    return b'U'+encoded.ljust(16,b'\0')+len(data).to_bytes(2,'big')+binascii.crc_hqx(data,65535).to_bytes(2,'big')

def send(port,name,data):
    def expect(word):
        reply=port.readline().strip()
        if reply!=word:
            raise IOError(f'Expected {word!r}, received {reply!r}. Check the PIC screen and re-enter BLUETOOTH.')
    port.write(header(name,data))
    expect(b'READY')
    for i in range(0,len(data),512):
        port.write(data[i:i+512])
        expect(b'ACK')
    expect(b'SAVED')

if __name__=='__main__':
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('json_file',type=Path)
    parser.add_argument('--port',required=True)
    parser.add_argument('--name')
    args=parser.parse_args()
    import serial
    data=payload(args.json_file)
    with serial.Serial(args.port,9600,timeout=15,write_timeout=5) as port:
        send(port,args.name or args.json_file.stem[:15],data)
    print('PIC verified and saved the song.')
