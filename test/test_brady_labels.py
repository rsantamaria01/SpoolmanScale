"""The serial harness rasters stay in the live printable rectangle."""
import subprocess
import tempfile
from pathlib import Path
root = Path(__file__).parents[1]
source = r'''
#include "fork/brady-test/labels.h"
#include <cassert>
#include <vector>
int main(){
 BradyStatus m511{};m511.model=BRADY_M511;m511.width=1500;
 BradyStatus mapped{};
 assert(bradyGeometryExperiment(m511,mapped) && mapped.width==450 && mapped.model==BRADY_M511);
 m511.x=206;assert(bradyGeometryExperiment(m511,mapped) && mapped.x==62);
 m511.x=400;assert(!bradyGeometryExperiment(m511,mapped));
 m511.x=0;m511.model=BRADY_UNKNOWN;assert(!bradyGeometryExperiment(m511,mapped));
 BradyStatus raw{};raw.width=75;
 BradyStatus converted{};
 assert(bradyGeometryExperiment(raw,converted));
 assert(raw.width==75 && raw.x==0 && raw.height==0 && raw.y==0);
 assert(converted.width==152 && converted.x==0 && converted.height==0 && converted.y==0);
 raw.width=50;raw.x=10;raw.height=100;raw.y=2;raw.die_cut=true;
 assert(bradyGeometryExperiment(raw,converted));
 assert(converted.width==102 && converted.x==20 && converted.height==203 && converted.y==4);
 raw.width=93;raw.x=1;assert(bradyGeometryExperiment(raw,converted));
 assert(converted.width==189 && converted.x==2);
 raw.x=2;assert(!bradyGeometryExperiment(raw,converted));
 raw.x=0;raw.width=0;assert(!bradyGeometryExperiment(raw,converted));
 raw.width=50;raw.height=0;raw.y=0;raw.die_cut=false;
 assert(bradyGeometryExperiment(raw,converted) && converted.height==0);
 raw.die_cut=true;assert(!bradyGeometryExperiment(raw,converted));
 raw.die_cut=false;raw.height=1;assert(!bradyGeometryExperiment(raw,converted));
 BradyStatus s{};s.width=125;s.height=240;
 std::vector<uint8_t> bytes(8194,0x55);LabelRaster image{};
 assert(bradyTestLabel(s,false,{bytes.data()+1,8192},image));
 assert(image.width==125&&image.height==240&&image.row_bytes==16&&image.length==3840);
 assert(bytes.front()==0x55&&bytes.back()==0x55);
 assert(image.pixels[0]&0x80);assert(image.pixels[15]&8);
 for(unsigned y=0;y<image.height;++y)assert(!(image.pixels[(y+1)*16-1]&7));
 assert(bradyGridDot(20)==160 && bradyGridDot(30)==240 && bradyGridDot(100)==799);
 s.height=0;assert(bradyTestLabel(s,true,{bytes.data()+1,8192},image));
 assert(image.height==56);
 unsigned ink=0;for(size_t i=0;i<image.length;++i)ink+=image.pixels[i]!=0;
 assert(ink>30 && ink<image.length/2);
 s.width=60;s.height=100;assert(bradyTestLabel(s,true,{bytes.data()+1,8192},image));
 s.width=30;assert(!bradyTestLabel(s,true,{bytes.data()+1,8192},image));
 s.width=125;s.height=10;assert(!bradyTestLabel(s,true,{bytes.data()+1,8192},image));
 s.height=240;assert(!bradyTestLabel(s,false,{bytes.data()+1,100},image));
 s.width=0;assert(!bradyTestLabel(s,false,{bytes.data()+1,8192},image));
 assert(bradyContinuousRows(1500)==432 && bradyContinuousRows(250)==72 && bradyContinuousRows(500)==144);
 assert(bradyGridDot(1,BRADY_M511)==12 && bradyGridDot(10,BRADY_M511)==118);
 s={};s.model=BRADY_M511;s.width=450;
 bytes.assign(32770,0x55);
 assert(bradyTestLabel(s,false,{bytes.data()+1,32768},image));
 assert(image.width==450 && image.height==86 && bytes.front()==0x55 && bytes.back()==0x55);
 assert(bradyTestLabel(s,true,{bytes.data()+1,32768},image));
 assert(image.height==230);
 uint8_t qr[qrcodegen_BUFFER_LEN_FOR_VERSION(1)],temp[sizeof(qr)];
 assert(qrcodegen_encodeText("WEB+SPOOLMAN:S-123",temp,qr,qrcodegen_Ecc_MEDIUM,1,1,qrcodegen_Mask_AUTO,true));
 for(unsigned y=0;y<116;++y)for(unsigned x=0;x<116;++x){
  const bool pixel=image.pixels[(57+y)*57+(324+x)/8]&(0x80u>>((324+x)%8));
  assert(pixel==qrcodegen_getModule(qr,int(x/4)-4,int(y/4)-4));
 }
 assert(bytes.front()==0x55 && bytes.back()==0x55);
 for(unsigned y=0;y<image.height;++y)assert(!(image.pixels[(y+1)*57-1]&0x3f));
 assert(!bradySpoolQr(image,449,0,4));
 assert(!bradySpoolQr(image,0,0,0));
 s.width=100;assert(bradyTestLabel(s,true,{bytes.data()+1,32768},image));
 assert(!bradyLabelHasQr(s));
 s.width=450;s.height=200;assert(!bradyLabelHasQr(s));
 s.height=213;assert(bradyLabelHasQr(s));
 for(unsigned raw_width:{250u,500u,750u,1000u,1500u}){
  BradyStatus media{};media.model=BRADY_M511;media.width=raw_width;
  assert(bradyGeometryExperiment(media,mapped) && mapped.width==raw_width*3/10);
  media.die_cut=true;media.height=1000;
  assert(bradyGeometryExperiment(media,mapped) && mapped.height==300);
 }
 s.width=450;s.height=144;assert(bradyTestLabel(s,true,{bytes.data()+1,32768},image) && !bradyLabelHasQr(s));
 s.height=145;assert(bradyTestLabel(s,true,{bytes.data()+1,32768},image));
}
'''
with tempfile.TemporaryDirectory() as tmp:
    cpp=Path(tmp)/"test.cpp"
    cpp.write_text(source)
    binary=Path(tmp)/"test"
    qr_dir = root/".pio/libdeps/wt32-sc01-plus/lvgl/src/extra/libs/qrcode"
    obj = Path(tmp)/"qr.o"
    subprocess.run(["cc","-std=c99","-I",str(qr_dir),"-c",str(root/"fork/brady-test/qr.c"),"-o",str(obj)],check=True)
    subprocess.run(["c++","-std=c++17","-Wall","-Wextra","-Werror","-I",str(root),"-I",str(root/"src"),"-I",str(qr_dir),str(cpp),str(obj),"-o",str(binary)],check=True)
    subprocess.run([str(binary)],check=True)
print("Brady label tests passed")
