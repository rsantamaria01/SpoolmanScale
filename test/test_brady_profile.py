"""M511 geometry does not change persisted models or other printers' stock."""
from pathlib import Path
import subprocess
import tempfile

root = Path(__file__).resolve().parents[1]
source = r'''
#include <cstring>
#include "services/brady.h"
#include "services/label_printer.cpp"
#include <cassert>
int main() {
  const auto model = static_cast<LabelPrinterModel>(10);
  const auto& p = labelPrinterProfile(model);
  assert(p.model == model && p.dpi == 300 && !p.direct_thermal && p.experimental);
  assert(p.protocol == static_cast<LabelPrinterProtocol>(3));
  assert(labelPrinterTakesMedia(model,38,30));
  assert(!labelPrinterTakesMedia(model,40,30));
  assert(!labelPrinterTakesMedia(model,38,50));
  assert(labelPrinterRasterWidth(model,38) == 450);
  assert(labelPrinterContentWidth(model,38) == 450);
  assert(labelPrinterRasterHeight(model,30) == 340);
  assert(labelPrinterRasterHeight(LP_MODEL_M220,30) == 240);
  assert(bradyContinuousRows(1500)==432);
  assert(bradyContinuousRows(500)==144);
  assert(bradyContinuousRows(250)==72);
  for (int i=1;i<=9;++i) {
    auto old = static_cast<LabelPrinterModel>(i);
    assert(labelPrinterProfile(old).model == old);
    assert(labelPrinterTakesMedia(old,38,30) == (old != LP_MODEL_NIIMBOT_M2));
  }
  assert(labelPrinterRasterWidth(LP_MODEL_M220,40)==576);
  assert(labelPrinterTakesMedia(LP_MODEL_M220,40,30));
  assert(labelPrinterTakesMedia(LP_MODEL_NIIMBOT_M2,50,30));
  LabelPrinterConfig c{}; c.model=LP_MODEL_M220; c.media_width_mm=50; c.media_length_mm=30;
  labelPrinterNextMedia(c);
  assert(c.media_width_mm==40 && c.media_length_mm==30);
  c.model=model; labelPrinterNextMedia(c);
  assert(c.media_width_mm==38 && c.media_length_mm==30);
  uint8_t pixels[57*340]{};
  LabelRaster image{450,340,57,pixels,sizeof(pixels),450};
  assert(labelPrinterRasterFits(model,image,38,30));
  image.height=354;
  assert(!labelPrinterRasterFits(model,image,38,30));
}
'''
with tempfile.TemporaryDirectory() as tmp:
    tmp = Path(tmp)
    (tmp / 'Arduino.h').write_text('#pragma once\n#include <string>\nusing String = std::string;\n')
    (tmp / 'hardware').mkdir()
    (tmp / 'hardware/sd_logger.h').write_text('#pragma once\ninline void logSDf(const char*,...) {}\n')
    (tmp / 'test.cpp').write_text(source)
    subprocess.run(['c++','-std=c++17','-Wall','-Wextra','-Werror','-ffunction-sections','-fdata-sections',
                    '-I',str(tmp),'-I',str(root/'src'),str(tmp/'test.cpp'),'-Wl,--gc-sections',
                    '-o',str(tmp/'test')],check=True)
    subprocess.run([str(tmp/'test')],check=True)
print('Brady profile tests passed')
