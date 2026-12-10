import struct, sys

p = r"C:\Users\dell\Desktop\Street Delivery\Street-Delivery.PBP"
data = open(p, "rb").read()
print("taille:", len(data))
print("magic:", data[:4])
print("version:", struct.unpack_from("<I", data, 4)[0])
offsets = struct.unpack_from("<8I", data, 8)
names = ["PARAM.SFO", "ICON0.PNG", "ICON1.PMF", "PIC0.PNG", "PIC1.PNG", "SND0.AT3", "DATA.PSP", "DATA.PSAR"]
for n, o in zip(names, offsets):
    print(n, hex(o))
psp_off = offsets[6]
psp = data[psp_off:offsets[7]]
print("DATA.PSP magic:", psp[:4])
if psp[:4] == b"\x7fELF":
    e_machine = struct.unpack_from("<H", psp, 18)[0]
    print("ELF e_machine:", hex(e_machine), "entry:", hex(struct.unpack_from("<I", psp, 24)[0]))
# PARAM.SFO
sfo_off = offsets[0]
sfo = data[sfo_off:offsets[1]]
print("SFO magic:", sfo[:4])
key_off, data_off, count = struct.unpack_from("<III", sfo, 8)
for i in range(count):
    ko, fmt, ln, mx, do = struct.unpack_from("<HHIII", sfo, 20 + i * 16)
    kstart = key_off + ko
    kend = sfo.index(b"\0", kstart)
    key = sfo[kstart:kend].decode("ascii", "replace")
    vstart = data_off + do
    val = sfo[vstart:vstart + ln]
    if fmt == 0x0204:
        val = val.rstrip(b"\0").decode("utf-8", "replace")
    elif fmt == 0x0404:
        val = struct.unpack_from("<I", val)[0]
    print(" ", key, "=", val)
