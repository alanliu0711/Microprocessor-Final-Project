"""Create a PMS1 raw image file from translated songs. Use a dedicated SD card."""
from pathlib import Path
import argparse
import struct
from upload_song import payload, header

def pack(paths):
    if len(paths)>12:
        raise ValueError('Maximum 12 songs')
    catalog=bytearray(512)
    catalog[:6]=b'PMS1'+bytes([1,len(paths)])
    sectors=bytearray()
    names=set()
    for idx,path in enumerate(paths):
        data=payload(path)
        name=header(path.stem[:15],data)[1:17]
        if name in names:
            raise ValueError('Duplicate song name')
        names.add(name)
        offset=16+32*idx
        catalog[offset:offset+16]=name
        struct.pack_into('<II',catalog,offset+16,1+len(sectors)//512,len(data))
        sectors.extend(data)
        sectors.extend(b'\xff'*(-len(data)%512))
    struct.pack_into('<I',catalog,8,1+len(sectors)//512)
    return catalog+sectors

if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('output',type=Path)
    p.add_argument('songs',type=Path,nargs='*')
    args=p.parse_args()
    data=pack(args.songs)
    with args.output.open('xb') as stream:
        stream.write(data)
    print(f'{len(data)//512} sectors written to {args.output}')
