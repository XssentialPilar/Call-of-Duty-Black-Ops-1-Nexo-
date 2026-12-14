# Repackage the local installation's icon group for rc.exe. No image conversion.
from pathlib import Path
import struct, sys
import pefile

def read_group(filename):
    pe=pefile.PE(str(filename),fast_load=True)
    pe.parse_data_directories(directories=[2])
    def entries(kind):
        return next(r for r in pe.DIRECTORY_ENTRY_RESOURCE.entries if r.id==kind).directory.entries
    def read(entry):
        item=entry.directory.entries[0].data.struct
        return pe.get_data(item.OffsetToData,item.Size)
    group=read(next(i for i in entries(14) if i.id==1))
    images={entry.id:read(entry) for entry in entries(3)}
    header=bytearray(group[:6])
    data=bytearray()
    base=6+16*int.from_bytes(group[4:6],'little')
    for attrs,n,image in struct.iter_unpack('<8sIH',group[6:]):
        assert len(images[image])==n
        header+=struct.pack('<8sII',attrs,n,base+len(data))
        data+=images[image]
        print(attrs[0] or 256,attrs[1] or 256,n)
    return bytes(header+data)

if __name__=='__main__':
    blob=read_group(sys.argv[1])
    if sys.argv[2].lower().endswith('.ico'):
        Path(sys.argv[2]).write_bytes(blob)
    elif read_group(sys.argv[2])!=blob:
        raise SystemExit("Icon group mismatch")
