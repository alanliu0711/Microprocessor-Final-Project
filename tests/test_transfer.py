import sys, unittest, struct
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'tools'))
from upload_song import send, payload, header
from pack_card import pack
class Peer:
    def __init__(self,replies):
        self.replies=iter(replies)
        self.frames=[]
    def write(self,data):
        self.frames.append(data)
    def readline(self):
        return next(self.replies,b'')
class TransferTests(unittest.TestCase):
    def test_ack_and_cut(self):
        data=bytes(516)
        for replies,count,ok in [([b'READY',b'ACK',b'ACK',b'SAVED'],3,True),([b'ERR'],1,False),([b'READY',b'ERR'],2,False),([b'READY',b'ACK',b'ACK',b'ERR'],3,False)]:
            peer=Peer(replies)
            if ok: send(peer,'test',data)
            else:
                with self.assertRaises(IOError): send(peer,'test',data)
            self.assertEqual(len(peer.frames),count)
            self.assertEqual(peer.frames[0],header('test',data))
    def test_image(self):
        paths=sorted((Path(__file__).resolve().parents[1]/'tools/output').glob('*.json'))
        image=pack(paths)
        self.assertEqual(image[:6],b'PMS1'+bytes([1,len(paths)]))
        self.assertEqual(struct.unpack_from('<I',image,8)[0]*512,len(image))
        for idx,p in enumerate(paths):
            start,size=struct.unpack_from('<II',image,32+idx*32)
            self.assertEqual(image[start*512:start*512+size],payload(p))
        self.assertEqual(len(pack([])),512)
        with self.assertRaises(ValueError): pack(paths[:1]*2)
