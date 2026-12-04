#include <Arduino.h>
#include <Preferences.h>
#include <ArduinoJson.h>
#include <esp_random.h>
#include "services/brady.h"
#include "labels.h"

static BradySession session;
static char ownership[37]{};
static bool identity_ok = false, first_claim = false;
static uint32_t boot_id = 0, job_id = 0;

static bool loadIdentity() {
  Preferences prefs;
  if (!prefs.begin("brady-test",false)) return false;
  String stored = prefs.getString("owner","");
  if (stored.isEmpty()) {
    // A present but unreadable identity must not silently be replaced.
    if (prefs.isKey("owner")) { prefs.end(); return false; }
    uint8_t id[16]; esp_fill_random(id,sizeof(id));
    id[6] = (id[6]&15)|64; id[8] = (id[8]&63)|128;
    snprintf(ownership,sizeof(ownership),
             "%02x%02x%02x%02x-%02x%02x-%02x%02x-%02x%02x-%02x%02x%02x%02x%02x%02x",
             id[0],id[1],id[2],id[3],id[4],id[5],id[6],id[7],id[8],id[9],
             id[10],id[11],id[12],id[13],id[14],id[15]);
    if (prefs.putString("owner",ownership) != 36) { prefs.end(); return false; }
    stored = prefs.getString("owner","");
    if (stored != ownership) { prefs.end(); return false; }
    first_claim = true;
  }
  prefs.end();
  if (stored.length() != 36) return false;
  stored.toCharArray(ownership,sizeof(ownership));
  uint8_t wire[17];
  return bradyOwnershipBytes({ownership,first_claim},wire);
}
static void result(BradyResult value) {
  static const char* names[] = {"OK","Transport failure","Ownership failure","Invalid status",
                              "Invalid raster","Device error","Unconfirmed (do not replay automatically)"};
  Serial.printf("Brady result: %s\n",names[value]);
}
static void showStatus() {
  const BradyStatus& s = session.status;
  Serial.printf("PICL width=%u x=%u height=%u y=%u die_cut=%u cartridge=%s valid=%04x errors=%04x job=%u\n",
                s.width,s.x,s.height,s.y,unsigned(s.die_cut),s.cartridge,s.valid,s.errors,unsigned(s.job));
}
static void logMedia() {
  static uint32_t previous = UINT32_MAX;
  if (session.status.model != BRADY_M511 || session.refresh_needed || session.refreshing ||
      !bradyReady(session.status) || previous == session.media_generation) return;
  previous = session.media_generation;
  const BradyStatus& s=session.status;
  JsonDocument doc;
  doc["model"]="M511"; doc["y_number"]=s.y_number; doc["cartridge"]=s.cartridge;
  doc["width"]=s.width; doc["x"]=s.x; doc["height"]=s.height; doc["y"]=s.y;
  doc["die_cut"]=s.die_cut;
  Serial.print("MEDIA JSON "); serializeJson(doc,Serial); Serial.println();
}
static void printLabel(bool spool) {
  if (!session.open) { result(BRADY_TRANSPORT); return; }
  const BradyResult ready = bradyStatus(session,1000);
  if (ready != BRADY_OK) { result(ready); return; }
  BradyStatus geometry = session.status;
  if (!bradyGeometryExperiment(session.status,geometry)) { result(BRADY_INVALID_STATUS); return; }
  uint8_t* pixels = static_cast<uint8_t*>(malloc(BRADY_MAX_JOB_BYTES));
  LabelRaster image{};
  if (!pixels || !bradyTestLabel(geometry,spool,{pixels,BRADY_MAX_JOB_BYTES},image)) {
    free(pixels); result(BRADY_INVALID_RASTER); return;
  }
  char name[21]; snprintf(name,sizeof(name),"%08lx-%08lx",(unsigned long)boot_id,(unsigned long)++job_id);
  Serial.printf("Printing %s, job=%s, %ux%u dots\n",spool?"MAKER / PLA / BLUE / 123":"border / 1 mm grid / BRADY OK",
                name,image.width,image.height);
  if (spool && session.status.model == BRADY_M511) Serial.println("QR payload: WEB+SPOOLMAN:S-123");
  result(bradyPrint(session,image,name,&geometry));
  free(pixels);
}
static bool addressValid(const char* address) {
  if (strlen(address) != 17) return false;
  for (unsigned i = 0; i < 17; ++i) {
    if (i%3 == 2) { if (address[i] != ':') return false; }
    else if (!isxdigit(static_cast<unsigned char>(address[i]))) return false;
  }
  return true;
}
static void command(const char* line) {
  if (strcmp(line,"scan") == 0) {
    if (session.open) { Serial.println("Disconnect before scanning"); return; }
    BleDevice devices[8]; BleScanConfig config{}; config.service_uuid="fd1c";
    const int count = bleScan(devices,8,config);
    Serial.printf("Scan: %d devices\n",count);
    for (int i=0;i<count;++i) Serial.printf("%s %s RSSI=%d\n",devices[i].address,devices[i].name,devices[i].rssi);
  } else if (strncmp(line,"connect ",8) == 0) {
    if (session.open) { Serial.println("Disconnect before connecting"); return; }
    if (!addressValid(line+8)) { Serial.println("Invalid address"); return; }
    BleDevice device{}; BleScanConfig config{};
    config.service_uuid="fd1c"; config.preferred=line+8;
    const int count=bleScan(&device,1,config);
    const BradyModel model=count==1 && strcasecmp(device.address,line+8)==0
        ? bradyModelFromName(device.name) : BRADY_UNKNOWN;
    if (model==BRADY_UNKNOWN) { Serial.println("Printer missing or unknown BLE name; not connecting"); return; }
    if (model==BRADY_M211 && !identity_ok) { Serial.println("Identity unavailable"); return; }
    Serial.printf("Model %s, dpi=%u\n",model==BRADY_M511?"M511":"M211",bradyDpi(model));
    const BradyResult r = bradyOpen(line+8,{ownership,first_claim},session,model);
    if (session.open && model==BRADY_M211) first_claim=false;
    result(r);showStatus();
    if (r==BRADY_OWNERSHIP) Serial.println("Close Brady app; hold printer power 5 s until Bluetooth LED pulses");
  } else if (strcmp(line,"status")==0) { result(bradyStatus(session,1000));showStatus(); }
  else if (strcmp(line,"snapshot")==0) {
    const char* json="{\"PropertyGetRequests\":[{\"ID\":\"0001\"},{\"ID\":\"0005\"},{\"ID\":\"0006\"},"
      "{\"ID\":\"0009\"},{\"ID\":\"000A\"},{\"ID\":\"0013\"},{\"ID\":\"0016\"},{\"ID\":\"0021\"},"
      "{\"ID\":\"0024\"},{\"ID\":\"0025\"},{\"ID\":\"0027\"},{\"ID\":\"0029\"},{\"ID\":\"001F\"},"
      "{\"ID\":\"0066\"},{\"ID\":\"004D\"},{\"ID\":\"000C\"},{\"ID\":\"000D\"},{\"ID\":\"000E\"},"
      "{\"ID\":\"000F\"},{\"ID\":\"0020\"},{\"ID\":\"0026\"},{\"ID\":\"002A\"},{\"ID\":\"001C\"},"
      "{\"ID\":\"0061\"},{\"ID\":\"005A\"}]}";
    uint8_t payload[768],packet[151]; BradyChunks chunks{};
    const size_t length=bradyPiclPacket(json,payload,sizeof(payload));
    if (!session.open || !bleTalkSelectWrite("a61ae408-3273-420c-a9db-0669f4f23b69",true) ||
        !bradyChunksBegin(chunks,{payload,length},bleTalkMaxWrite())) { Serial.println("Snapshot unavailable"); return; }
    size_t n;
    while ((n=bradyChunkNext(chunks,packet,sizeof(packet)))) {
      if (!bleTalkSend(packet,n)) { Serial.println("Snapshot write failed; no retry"); return; }
    }
    Serial.println("Read-only snapshot requested");
  }
  else if (strcmp(line,"print test")==0) printLabel(false);
  else if (strcmp(line,"print spool")==0) printLabel(true);
  else if (strcmp(line,"part none")==0 && session.status.model==BRADY_M511) {
    session.status.omit_part=true; Serial.println("M511 part command omitted for next jobs");
  }
  else if (strcmp(line,"cut")==0) result(bradyCut(session));
  else if (strcmp(line,"disconnect")==0) result(bradyClose(session));
  else Serial.println("Commands: scan | connect <address> | status | print test | print spool | cut | disconnect");
}
void setup() {
  Serial.begin(115200); delay(500);
  // The shared transport retains controller RAM only when its normal boot key is on.
  if (!bleStackAvailable()) {
    Preferences prefs;
    if (!prefs.begin("spoolscale",false) || prefs.putBool("ble_on",true)!=1) {
      Serial.println("Cannot persist BLE boot enable; stopped"); return;
    }
    prefs.end();Serial.println("BLE enabled for next boot; restarting once");delay(100);ESP.restart();
  }
  identity_ok=loadIdentity();boot_id=esp_random();
  Serial.printf("M211/M511 harness ready; persisted ownership %s; no automatic print\n",identity_ok?"OK":"FAILED");
}
void loop() {
  static char line[80]; static size_t used=0; static bool overflow=false;
  while (Serial.available()) {
    const char c=char(Serial.read());
    if(c=='\r')continue;
    if(c=='\n') {
      line[used]=0;
      if(overflow)Serial.println("Command too long; discarded");
      else if(used)command(line);
      used=0;overflow=false;
    } else if(used+1<sizeof(line))line[used++]=c;
    else overflow=true;
  }
  if(session.open && bleTalkConnected()) { bradyStatus(session,0); logMedia(); }
  delay(10);
}
