"""Wire encoders. One complete packet per CS, no header."""
import struct
PADS=[j for j in range(26) if j not in (9,10,11)]+[27,28,34,35,40,41,42,43,54,55]
def encode(app,*values):
    count,limit,fmt={1:(1,1<<33,'Q'),2:(8,4096,'8I'),3:(1,1024,'H'),4:(1,256,'B')}[app]
    if len(values)!=count or any(type(x)!=int or not 0<=x<limit for x in values):
        raise ValueError('bad width, count or value')
    if app==1:
        values=(sum((values[0]>>i&1)<<pin for i,pin in enumerate(PADS)),)
    return struct.pack('<'+fmt,*values)
if __name__=='__main__':
    import sys
    print(encode(*(int(x,0) for x in sys.argv[1:])).hex(' '))
