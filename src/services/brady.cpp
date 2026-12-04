#include "services/brady.h"

#include <Arduino.h>
#include <ArduinoJson.h>
#include <esp_random.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include "hardware/sd_logger.h"

static const char* BRADY_SERVICE = "fd1c";
static const char* BRADY_SESSION = "fc0018d8-cf12-46be-87b1-cce29b1e6c34";
static const char* BRADY_REQUEST = "a61ae408-3273-420c-a9db-0669f4f23b69";
static const char* BRADY_RESPONSE = "786af345-1b68-c594-c643-e2867da117e3";
static const char* BRADY_PRINT = "7d9d9a4d-b530-4d13-8d61-e0ff445add19";
static const uint8_t PICL_GUID[] = {
  0x96, 0xc2, 0xf7, 0x4a, 0x1d, 0x21, 0x42, 0x32,
  0x86, 0x78, 0x20, 0xef, 0xe9, 0x7b, 0xc2, 0xd3
};
static const char* PROPERTY_IDS[] = {
  "000C", "000D", "000E", "000F", "0005", "0006", "0009", "000A", "0021", "0025", "0027", "0013", "002A"
};
constexpr uint16_t REQUIRED = (1u << 13) - 1;
constexpr uint32_t STATUS_WAIT_MS = 12000, PRINT_WAIT_MS = 60000;

static uint32_t readU32(const uint8_t* p) {
  return uint32_t(p[0]) | uint32_t(p[1]) << 8 | uint32_t(p[2]) << 16 | uint32_t(p[3]) << 24;
}
static void writeU32(uint8_t* p, uint32_t v) {
  for (unsigned i = 0; i < 4; ++i) p[i] = uint8_t(v >> (8 * i));
}
static int hexDigit(char c) {
  if (c >= '0' && c <= '9') return c - '0';
  if (c >= 'a' && c <= 'f') return c - 'a' + 10;
  if (c >= 'A' && c <= 'F') return c - 'A' + 10;
  return -1;
}
bool bradyOwnershipBytes(const BradyOwnership& ownership, uint8_t out[17]) {
  if (!out || !ownership.guid || strlen(ownership.guid) != 36) return false;
  uint8_t rfc[16];
  size_t pos = 0;
  for (unsigned i = 0; i < 16; ++i) {
    if (pos == 8 || pos == 13 || pos == 18 || pos == 23)
      if (ownership.guid[pos++] != '-') return false;
    int hi = hexDigit(ownership.guid[pos++]), lo = hexDigit(ownership.guid[pos++]);
    if (hi < 0 || lo < 0) return false;
    rfc[i] = uint8_t(hi * 16 + lo);
  }
  static const uint8_t order[] = {3, 2, 1, 0, 5, 4, 7, 6, 8, 9, 10, 11, 12, 13, 14, 15};
  for (unsigned i = 0; i < 16; ++i) out[i] = rfc[order[i]];
  out[16] = ownership.first_claim ? 1 : 0;
  return true;
}
bool bradyChunksBegin(BradyChunks& chunks, BleBlock payload, size_t max_write) {
  chunks = {};
  if (!payload.data || !payload.len || payload.len > BRADY_MAX_JOB_BYTES || max_write <= 3) return false;
  chunks.payload = payload;
  chunks.capacity = max_write - 3 < 148 ? max_write - 3 : 148;
  return (payload.len + chunks.capacity - 1) / chunks.capacity <= 65536;
}
size_t bradyChunkNext(BradyChunks& c, uint8_t* out, size_t capacity) {
  if (!out || c.offset >= c.payload.len || !c.capacity) return 0;
  const size_t left = c.payload.len - c.offset;
  const size_t n = left < c.capacity ? left : c.capacity;
  if (capacity < n + 3) return 0;
  const bool last = n == left, flush = c.since_flush + n >= 4096;
  out[0] = last ? 3 : flush ? 2 : 1;
  out[1] = uint8_t(c.sequence); out[2] = uint8_t(c.sequence >> 8);
  memcpy(out + 3, c.payload.data + c.offset, n);
  c.offset += n; ++c.sequence;
  c.since_flush = last || flush ? 0 : c.since_flush + n;
  return n + 3;
}
size_t bradyPiclPacket(const char* json, uint8_t* out, size_t capacity) {
  if (!json || !out) return 0;
  const size_t n = strlen(json);
  if (!n || n > BRADY_PICL_BYTES || capacity < n + 20) return 0;
  memcpy(out, PICL_GUID, 16); writeU32(out + 16, n); memcpy(out + 20, json, n);
  return n + 20;
}

static bool number(const char* text, uint16_t max, uint16_t& out) {
  if (!text || !*text) return false;
  uint32_t value = 0;
  for (const char* p = text; *p; ++p) {
    if (*p < '0' || *p > '9') return false;
    value = value * 10 + unsigned(*p - '0');
    if (value > max) return false;
  }
  out = value;
  return true;
}
static void mediaChanged(BradySession& s, bool restart = false) {
  if (s.status.model != BRADY_M511) return;
  ++s.media_generation;
  if (!s.refreshing || restart) {
    s.refresh_needed = true;
    if (s.refreshing) s.status.valid = 0;
  }
}
static void applyProperty(BradySession& s, JsonObjectConst item) {
  const char* id = item["ID"], *value = item["Value"], *status = item["Status"];
  if (!id) return;
  const bool success = status && strcmp(status, "Successful") == 0 && value;
  logSDf("Brady: PICL %s value=%s status=%s", id, value ? value : "?", status ? status : "?");
  if (strcmp(id, "0029") == 0) {
    if (!success || !s.job_name[0]) return;
    const size_t n = strlen(s.job_name);
    if (strncmp(value, s.job_name, n) != 0 || value[n] != ':') return;
    const char* result = value + n + 1;
    if (*result == ' ') ++result;
    if (strcmp(result, "Successful") == 0) s.status.job = BRADY_JOB_SUCCESS;
    if (strcmp(result, "Failed") == 0) s.status.job = BRADY_JOB_FAILED;
    return;
  }
  if (s.status.model == BRADY_M511 && strcmp(id,"004D") == 0) {
    if (!success || !*value || strlen(value)>32) { s.status.valid &= ~(1u<<13); mediaChanged(s); return; }
    if (strcmp(s.status.y_number,value)) mediaChanged(s,s.status.y_number[0]!=0);
    snprintf(s.status.y_number,sizeof(s.status.y_number),"%s",value);
    s.status.valid |= 1u<<13; return;
  }
  if (s.status.model == BRADY_M511 && strcmp(id,"0066") == 0) {
    if (!success || (strcmp(value,"True") && strcmp(value,"False"))) {
      s.status.valid &= ~(1u<<14); mediaChanged(s); return;
    }
    const bool open = strcmp(value,"True")==0;
    if (s.status.locked_open != open) mediaChanged(s,true);
    s.status.locked_open=open; s.status.valid |= 1u<<14; return;
  }
  for (unsigned i = 0; i < 13; ++i) {
    if (strcmp(id, PROPERTY_IDS[i]) != 0) continue;
    const uint16_t bit = 1u << i;
    const BradyStatus previous = s.status;
    s.status.valid &= ~bit;
    if (s.status.model == BRADY_M511 && (i<4 || i==5 || i==7 || i>=11)) {
      char old[65];
      if (i<4) {
        const uint16_t fields[]={previous.width,previous.x,previous.height,previous.y};
        snprintf(old,sizeof(old),"%u",fields[i]);
      } else if (i==12) snprintf(old,sizeof(old),"%s",previous.cartridge);
      else snprintf(old,sizeof(old),"%s",(i==11 ? previous.die_cut : bool(previous.errors&bit))?"True":"False");
      const bool unsupported = i==12 && status && strcmp(status,"Property Not Found")==0;
      if (unsupported ? previous.cartridge[0]!=0 : (!success || strcmp(old,value)))
        mediaChanged(s,(!success && !unsupported) || ((previous.valid&bit) && !unsupported) || i==5 || i==7);
    }
    // This M511 firmware explicitly does not implement cartridge property 002A.
    if (i == 12 && s.status.model == BRADY_M511 && status &&
        strcmp(status,"Property Not Found") == 0) {
      s.status.cartridge[0] = 0; s.status.valid |= bit; return;
    }
    if (!success) return;
    if (i == 12) {
      if (!*value || strlen(value) > 64) return;
      snprintf(s.status.cartridge,sizeof(s.status.cartridge),"%s",value);
      s.status.valid |= bit;
      return;
    }
    if (i == 11) {
      if (strcmp(value,"True") == 0) s.status.die_cut = true;
      else if (strcmp(value,"False") == 0) s.status.die_cut = false;
      else return;
      s.status.valid |= bit;
      return;
    }
    if (i < 4) {
      uint16_t parsed;
      if (!number(value, i < 2 ? 9999 : 7310, parsed) || (i == 0 && !parsed)) return;
      uint16_t* fields[] = {&s.status.width, &s.status.x, &s.status.height, &s.status.y};
      *fields[i] = parsed;
    } else {
      if (strcmp(value, "True") == 0) s.status.errors |= bit;
      else if (strcmp(value, "False") == 0) s.status.errors &= ~bit;
      else return;
    }
    s.status.valid |= bit;
    return;
  }
}
static bool parsePicl(BradySession& s, const uint8_t* json, size_t length) {
#ifdef BRADY_BENCH_TRACE
  Serial.printf("PICL JSON %.*s\n",int(length),reinterpret_cast<const char*>(json));
#endif
  JsonDocument doc;
  if (deserializeJson(doc, json, length, DeserializationOption::NestingLimit(5))) return false;
  if (!doc["PropertyGetResponses"].is<JsonArray>()) return false;
  for (JsonObjectConst item : doc["PropertyGetResponses"].as<JsonArrayConst>()) {
    for (const char* key : {"ID", "Value", "Status"}) {
      const JsonString text = item[key].as<JsonString>();
      if (text && strlen(text.c_str()) != text.size()) return false;
    }
    applyProperty(s, item);
  }
  return true;
}
bool bradyReceive(BradySession& s, const uint8_t* data, size_t length) {
  if (s.malformed || (!data && length)) return false;
  for (size_t i = 0; i < length; ++i) {
    s.rx[s.received++] = data[i];
    if (s.received <= 16 && s.rx[s.received - 1] != PICL_GUID[s.received - 1]) s.malformed = true;
    if (s.received >= 20) {
      const uint32_t n = readU32(s.rx + 16);
      if (!n || n > BRADY_PICL_BYTES) s.malformed = true;
      else if (s.received == n + 20) {
        if (!parsePicl(s, s.rx + 20, n)) s.malformed = true;
        s.received = 0;
      }
    }
    if (s.malformed) { s.status.valid = 0; return false; }
  }
  return true;
}
bool bradyReady(const BradyStatus& s) {
  BradyStatus dots{};
  const uint16_t required = s.model == BRADY_M511 ? 0x7fff : REQUIRED;
  return (s.valid & required) == required && !s.errors && !s.locked_open && bradyGeometryExperiment(s,dots);
}

static bool rasterValid(const LabelRaster& image) {
  if (!image.pixels || !image.width || image.width > 450 || !image.height || image.height > 7310 ||
      image.row_bytes != (image.width + 7) / 8 || image.length > BRADY_MAX_JOB_BYTES ||
      image.length != size_t(image.row_bytes) * image.height) return false;
  const uint8_t mask = (1u << ((8 - image.width % 8) % 8)) - 1;
  for (unsigned y = 0; y < image.height; ++y)
    if (image.pixels[size_t(y + 1) * image.row_bytes - 1] & mask) return false;
  return true;
}
static bool jobNameValid(const char* name) {
  if (!name || !*name || strlen(name) > 32) return false;
  for (const char* p = name; *p; ++p)
    if (!((*p >= 'a' && *p <= 'z') || (*p >= 'A' && *p <= 'Z') ||
          (*p >= '0' && *p <= '9') || *p == '-')) return false;
  return true;
}
const char* bradyPartName(const BradyStatus& s) {
  if (s.model == BRADY_M511)
    return strcmp(s.y_number,"5153508") == 0 ? "M5C-1500-5" : nullptr;
  return s.model == BRADY_M211 && strcmp(s.cartridge,"72") == 0 ? "M21-750" : nullptr;
}

size_t bradyVgl(const LabelRaster& image, const BradyStatus& s, const char* name,
               uint8_t* out, size_t capacity) {
  if ((s.model == BRADY_M511 && !s.omit_part && !bradyPartName(s)) ||
      !out || !rasterValid(image) || !jobNameValid(name) || strlen(name) != 32 ||
      image.width != s.width || s.width > bradyMaxWidth(s.model) ||
       uint32_t(s.width) + s.x > (s.model == BRADY_M511 ? 512u : 192u) ||
      uint32_t(image.height) + s.y > 7310 ||
      (s.die_cut ? (!s.height || image.height != s.height) : s.height != 0)) return 0;
  for (const char* p = name; *p; ++p) if (hexDigit(*p) < 0) return 0;
  size_t n = 0;
  bool fits = true;
  if (capacity > BRADY_MAX_JOB_BYTES) capacity = BRADY_MAX_JOB_BYTES;
  auto append = [&](const void* bytes, size_t size) {
    if (size > capacity - n) { fits = false; return; }
    memcpy(out + n, bytes, size); n += size;
  };
  // The successful app BLE stream starts with JobName, not a file-container header.
  static const uint8_t name_cmd[] = {2,'K',0,10};
  append(name_cmd,sizeof(name_cmd)); append(name,32);
  static const uint8_t settings[] = {13,2,'K',0,9,'M','2','1','-','7','5','0',13,
    2,'p','+','0','0',2,'o','+','0','0',2,'O','+','0','0',2,'b','+','0','0',2,'M',1,2,'K',0,12};
  const bool m511 = s.model == BRADY_M511;
  if (m511) {
    // Observed on the maintainer's M5C 1.5-inch stock; not a cartridge lookup table.
    static const uint8_t setup[] = {13,2,'K',0,9,'M','5','C','-','1','5','0','0','-','5',13,
      2,'D','+','0','0','0','1',2,'C','+','0','0','0','1',2,'c',0,
      2,'p','+','0','0',2,'o','+','0','0',2,'O','+','0','0',2,'b','+','0','0',2,'M',0,2,'K',0,12};
    if (s.omit_part) { append(setup,1); append(setup+16,sizeof(setup)-16); }
    else append(setup,sizeof(setup));
  } else if (strcmp(s.cartridge,"72") == 0) append(settings,sizeof(settings));
  else {
    // No licensed 002A-to-part table: do not misidentify unknown stock as M21-750.
    append(settings,1); append(settings+12,sizeof(settings)-12);
  }
  const uint16_t page_width = image.width+(m511 ? 0 : s.x), page_height = image.height+(m511 ? 0 : s.y);
  char digits[11]; snprintf(digits,sizeof(digits),"%04u%04u",page_width,page_height);
  append(digits,8);
  static const uint8_t image_start[] = {2,'W',0,2,'A',2,'Q',2,'a',
    2,'I','B','U','l','b','l','0',13,'X',0,0,'Y',0,0};
  append(image_start+(m511 ? 3 : 0),sizeof(image_start)-(m511 ? 3 : 0));
  if (fits && !m511) {
    out[n - 5] = uint8_t(s.x); out[n - 4] = uint8_t(s.x >> 8);
    out[n - 2] = uint8_t(s.y); out[n - 1] = uint8_t(s.y >> 8);
  }
  for (unsigned y = 0; y < image.height && fits; ++y) {
    uint8_t row[452] = {0x81,0};
    size_t runs = 0;
    const uint8_t* pixels = image.pixels + size_t(y) * image.row_bytes;
    for (unsigned x = 0; x < image.width;) {
      const bool black = pixels[x / 8] & (0x80u >> (x % 8));
      unsigned run = 1;
      while (run < 128 && x + run < image.width &&
             bool(pixels[(x + run) / 8] & (0x80u >> ((x + run) % 8))) == black) ++run;
      row[2 + runs++] = (black ? 0x80 : 0) | uint8_t(run - 1);
      x += run;
    }
    // Wide alternating rows cannot fit the VGL one-byte RLE count.
    if (runs > 255) {
      row[0] = 0x80; row[1] = uint8_t(image.row_bytes);
      append(row,2); append(pixels,image.row_bytes);
    } else {
      row[1] = uint8_t(runs); append(row,runs + 2);
    }
  }
  const uint16_t end_y = image.height + s.y;
  const uint8_t end[] = {'Y',uint8_t(end_y),uint8_t(end_y >> 8),255,255,13,
                         2,'a',2,'G',2,'A',2,'K',0,11};
  append(end+(m511 ? 3 : 0),sizeof(end)-(m511 ? 3 : 0));
  return fits ? n : 0;
}

static bool pump(BradySession& s, uint32_t wait_ms) {
  uint8_t bytes[256];
  const size_t n = bleTalkRead(bytes,sizeof(bytes),wait_ms);
  if (bleTalkRxOverflowed()) { s.malformed = true; s.status.valid = 0; return false; }
  return bradyReceive(s,bytes,n) && bleTalkConnected();
}
static bool drain(BradySession& s) {
  const uint32_t from = millis();
  uint8_t bytes[256];
  do {
    const size_t n = bleTalkRead(bytes,sizeof(bytes),0);
    if (bleTalkRxOverflowed() || !bradyReceive(s,bytes,n) || !bleTalkConnected()) return false;
    if (!n) return !s.received;
  } while (millis() - from < 1000);
  return false;
}
static bool sendChunks(BradySession& s, const char* characteristic, BleBlock block) {
  if (!bleTalkSelectWrite(characteristic,true)) return false;
  BradyChunks chunks;
  if (!bradyChunksBegin(chunks,block,bleTalkMaxWrite())) return false;
  uint8_t packet[151]; size_t n;
  const uint32_t from = millis(), generation = s.media_generation;
  while ((n = bradyChunkNext(chunks,packet,sizeof(packet)))) {
    if (millis() - from >= PRINT_WAIT_MS || !bleTalkSend(packet,n) || !pump(s,0)) return false;
    if (s.status.errors || (strcmp(characteristic,BRADY_PRINT)==0 &&
        (generation != s.media_generation || s.refresh_needed || s.refreshing))) return false;
    if (packet[0] == 2) delay(10);
  }
  return true;
}
static bool request(BradySession& s, const char* json) {
  uint8_t bytes[512];
  const size_t n = bradyPiclPacket(json,bytes,sizeof(bytes));
  return n && sendChunks(s,BRADY_REQUEST,{bytes,n});
}
BradyResult bradyStatus(BradySession& s, uint32_t wait_ms) {
  if (!s.open || !bleTalkConnected()) return BRADY_TRANSPORT;
  if (wait_ms > STATUS_WAIT_MS) wait_ms = STATUS_WAIT_MS;
  const uint32_t from = millis();
  do {
    if (!pump(s,10)) return s.malformed ? BRADY_INVALID_STATUS : BRADY_TRANSPORT;
    if (s.status.errors) return BRADY_DEVICE_ERROR;
    if (s.refresh_needed && !s.received && !s.status.errors && !s.status.locked_open) {
      s.refresh_needed=false; s.refreshing=true; s.status.valid=0;
      if (!request(s,"{\"PropertyGetRequests\":[{\"ID\":\"000C\"},{\"ID\":\"000D\"},{\"ID\":\"000E\"},{\"ID\":\"000F\"},"
          "{\"ID\":\"0005\"},{\"ID\":\"0006\"},{\"ID\":\"0009\"},{\"ID\":\"000A\"},{\"ID\":\"0021\"},{\"ID\":\"0025\"},"
          "{\"ID\":\"0027\"},{\"ID\":\"0013\"},{\"ID\":\"002A\"},{\"ID\":\"004D\"},{\"ID\":\"0066\"}]}")) return BRADY_TRANSPORT;
    }
    if (bradyReady(s.status) && !s.received && !s.refresh_needed) { s.refreshing=false; return BRADY_OK; }
  } while (millis() - from < wait_ms);
  return BRADY_INVALID_STATUS;
}
BradyResult bradyOpen(const char* address, const BradyOwnership& ownership, BradySession& s,
                      BradyModel model) {
  if (s.open || bleTalkConnected()) return BRADY_TRANSPORT;
  s = {};
  if (!bradyDpi(model)) return BRADY_INVALID_STATUS;
  s.status.model = model;
  uint8_t bytes[17];
  if (model == BRADY_M211 && !bradyOwnershipBytes(ownership,bytes)) return BRADY_OWNERSHIP;
  const BleTalkEndpoint ep{BRADY_SERVICE,BLE_PROP_WRITE,
                          model == BRADY_M211 ? BRADY_SESSION : BRADY_REQUEST,BRADY_RESPONSE,
                          model == BRADY_M511};
  if (bleTalkOpen(address,ep,nullptr) != BLE_WRITE_OK) return BRADY_TRANSPORT;
  s.open = true;
  logSD("Brady: connected");
  if (model == BRADY_M211) {
    if (!bleTalkSelectWrite(BRADY_SESSION,true) || !bleTalkSend(bytes,sizeof(bytes))) {
      bradyClose(s); return BRADY_OWNERSHIP;
    }
    logSDf("Brady: session claim written, flag=%u",unsigned(bytes[16]));
  } else logSD("Brady: M511, no ownership write");
  static const char subscribe[] = "{\"PropertySubscribeRequests\":[{\"ID\":\"000C\"},{\"ID\":\"000D\"},"
      "{\"ID\":\"000E\"},{\"ID\":\"000F\"},{\"ID\":\"0005\"},{\"ID\":\"0006\"},{\"ID\":\"0009\"},"
      "{\"ID\":\"000A\"},{\"ID\":\"0021\"},{\"ID\":\"0025\"},{\"ID\":\"0027\"},"
      "{\"ID\":\"0013\"},{\"ID\":\"002A\"},{\"ID\":\"0029\"}]}";
  s.refreshing = model == BRADY_M511;
  if (model == BRADY_M511 && !request(s,"{\"PropertySubscribeRequests\":[{\"ID\":\"004D\"},{\"ID\":\"0066\"}]}")) {
    bradyClose(s); return BRADY_TRANSPORT;
  }
  if (!request(s,subscribe)) { bradyClose(s); return BRADY_TRANSPORT; }
  return bradyStatus(s,STATUS_WAIT_MS);
}
BradyResult bradyPrint(BradySession& s, const LabelRaster& image, const char* name,
                       const BradyStatus* geometry) {
  if (!s.open || !bleTalkConnected()) return BRADY_TRANSPORT;
  const BradyStatus raw = s.status;
  const uint32_t generation = s.media_generation;
  auto mediaMatches = [&]() {
    return !s.refresh_needed && !s.refreshing && generation == s.media_generation &&
        bradyReady(s.status) && raw.width == s.status.width && raw.height == s.status.height &&
        raw.x == s.status.x && raw.y == s.status.y && raw.die_cut == s.status.die_cut &&
        strcmp(raw.cartridge,s.status.cartridge) == 0;
  };
  if (!drain(s) || s.malformed || !mediaMatches()) return BRADY_INVALID_STATUS;
  if (raw.width != s.status.width || raw.height != s.status.height ||
      raw.x != s.status.x || raw.y != s.status.y || raw.die_cut != s.status.die_cut ||
      strcmp(raw.cartridge,s.status.cartridge) != 0) return BRADY_INVALID_STATUS;
  BradyStatus dots{};
  if (!bradyGeometryExperiment(s.status,dots)) return BRADY_INVALID_STATUS;
  if (geometry && (geometry->width != dots.width || geometry->x != dots.x ||
                   geometry->height != dots.height || geometry->y != dots.y ||
                   geometry->die_cut != dots.die_cut)) return BRADY_INVALID_RASTER;
  if (!jobNameValid(name)) return BRADY_INVALID_RASTER;
  if (s.status.width != 75 || s.status.x || s.status.height || s.status.y || s.status.die_cut ||
      strcmp(s.status.cartridge,"72") != 0)
    logSDf("Brady: EXPERIMENTAL PICL geometry width=%u x=%u height=%u y=%u die_cut=%u; 1/100-inch units and offsets unverified",
           s.status.width,s.status.x,s.status.height,s.status.y,unsigned(s.status.die_cut));
  // A boot nonce plus monotonic counter survives session reopen and caller name reuse.
  static const uint32_t nonce[] = {esp_random(),esp_random(),esp_random()};
  static uint32_t sequence = 0;
  if (sequence == UINT32_MAX) return BRADY_INVALID_RASTER;
  char wire_name[33];
  snprintf(wire_name,sizeof(wire_name),"%08lx%08lx%08lx%08lx",(unsigned long)nonce[0],
           (unsigned long)nonce[1],(unsigned long)nonce[2],(unsigned long)++sequence);
  uint8_t* bytes = static_cast<uint8_t*>(malloc(BRADY_MAX_JOB_BYTES));
  if (!bytes) return BRADY_INVALID_RASTER;
  const size_t n = bradyVgl(image,dots,wire_name,bytes,BRADY_MAX_JOB_BYTES);
  if (!n) { free(bytes); return BRADY_INVALID_RASTER; }
#ifdef BRADY_BENCH_TRACE
  Serial.printf("VGL bytes=%u hex=",unsigned(n));
  for (size_t i=0;i<n;++i) Serial.printf("%02x",bytes[i]);
  Serial.println();
#endif
  snprintf(s.job_name,sizeof(s.job_name),"%s",wire_name); s.status.job = BRADY_JOB_PENDING;
  logSDf("Brady: submit %s as job %s",name,s.job_name);
  const bool sent = sendChunks(s,BRADY_PRINT,{bytes,n});
  free(bytes);
  // Some bytes may have landed even on failure; never replay this job automatically.
  if (s.status.errors || s.status.job == BRADY_JOB_FAILED) return BRADY_DEVICE_ERROR;
  if (!sent || !mediaMatches()) return BRADY_UNCONFIRMED;
  const uint32_t from = millis();
  while (millis() - from < PRINT_WAIT_MS) {
    if (!pump(s,50)) return BRADY_UNCONFIRMED;
    if (s.status.errors || s.status.job == BRADY_JOB_FAILED) return BRADY_DEVICE_ERROR;
    if (!mediaMatches()) return BRADY_UNCONFIRMED;
    if (s.status.job == BRADY_JOB_SUCCESS) {
      logSDf("Brady: job %s Successful",s.job_name); return BRADY_OK;
    }
  }
  return BRADY_UNCONFIRMED;
}
BradyResult bradyCut(BradySession& s) {
  if (!s.open || !bleTalkConnected()) return BRADY_TRANSPORT;
  if (!drain(s) || !bradyReady(s.status)) return BRADY_INVALID_STATUS;
  return request(s,"{\"PropertySetRequests\":[{\"ID\":\"0004\",\"Value\":\"True\"}]}")
      ? BRADY_UNCONFIRMED : BRADY_TRANSPORT;
}
BradyResult bradyClose(BradySession& s) {
  s.open = false; s.status.valid = 0;
  return bleTalkClose() == BLE_WRITE_OK ? BRADY_OK : BRADY_TRANSPORT;
}
