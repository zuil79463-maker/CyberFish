"""Render device output at native pixel scale without external dependencies."""
import subprocess, struct, zlib
from pathlib import Path

def chunk(kind, data):
    return struct.pack('>I', len(data))+kind+data+struct.pack('>I', zlib.crc32(kind+data))

def png(path, width, rows):
    header=struct.pack('>IIBBBBB',width,len(rows),8,2,0,0,0)
    path.write_bytes(b'\x89PNG\r\n\x1a\n'+chunk(b'IHDR',header)+
                     chunk(b'IDAT',zlib.compress(b''.join(b'\0'+r for r in rows)))+chunk(b'IEND',b''))

out=Path('build-host')
def tank_view(tile,ms):
    data=subprocess.check_output([str(out/'preview.exe'),'-1',str(tile),str(ms)])
    return [data[y*1440:(y+1)*1440] for y in range(320)]

png(out/'aquarium.png',480,tank_view(-1,500))
world=[]
for i in (0,2):
    world.extend(a+b for a,b in zip(tank_view(i,500),tank_view(i+1,500)))
png(out/'aquarium-world.png',960,world)
rows=[]
for k in range(13):
    views=[]
    for angle in (0,45,90,135,180,270):
        pixels=subprocess.check_output([str(out/'preview.exe'),str(k),str(angle),'500'])
        frame=[pixels[y*1440:y*1440+1440] for y in range(320)]
        if angle==0: png(out/f'fish-{k}.png',480,frame)
        views.append([line[80*3:400*3] for line in frame[42:318]])
    rows.extend(map(b''.join,zip(*views)))
png(out/'angles.png',1920,rows)
tiles=[]
for k in range(13):
    pixels=subprocess.check_output([str(out/'preview.exe'),str(k),'0','500'])
    frame=[pixels[y*1440:y*1440+1440] for y in range(320)]
    png(out/f'fish-{k}.png',480,frame)
    tiles.append([line[96*3:384*3] for line in frame[46:318]])
tiles.extend([[bytes(864)]*272]*2)
grid=[]
for i in range(0,len(tiles),3):
    grid.extend(map(b''.join,zip(*tiles[i:i+3])))
png(out/'catalog.png',864,grid)
