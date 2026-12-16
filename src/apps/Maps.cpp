#include "apps/Maps.h"
#include "hw/Hardware.h"
#include "net/Internet.h"
#include <Preferences.h>
#include <SD.h>
#include <esp_heap_caps.h>
#include <esp_rom_crc.h>
#include <mbedtls/base64.h>
#include <math.h>
#include <miniz.h>
#include <new>
#include "core/Wire.h"
Maps maps;
// CRC-32 (zlib's) with the running value not inverted (start 0xffffffff, invert the end), by the ROM's routine,
// which inverts at both ends itself.
uint32_t mapCrc(uint32_t crc, const uint8_t* bytes, size_t size) { return ~esp_rom_crc32_le(~crc, bytes, size); }
namespace {
const uint32_t Pixels = 256 * 256;
uint32_t u32(const uint8_t* p) { return uint32_t(p[0]) | uint32_t(p[1]) << 8 | uint32_t(p[2]) << 16 | uint32_t(p[3]) << 24; }
void put32(uint8_t* p, uint32_t v) {
  for(int i = 0; i < 4; i++) p[i] = v >> (i * 8);
}
#if !defined(MM_COMPACT)
#include "apps/BaseMapData.h"
// The built-in base map (tools/gen/basemap.py): zoom 4 (Europe) to 8 (the Netherlands), shown where the SD has no
// tile. Each tile is a zlib stream of an .mmt payload; the miniz state exceeds the loop stack, so it is on the heap.
bool baseTile(int z, int x, int y, uint16_t* pixels) {
  for(auto& r : basemap::refs) {
    if(r.z != z || r.x != x || r.y != y) continue;
    auto* raw = (uint8_t*)heap_caps_malloc(r.size, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    auto* codec = (tinfl_decompressor*)malloc(sizeof(tinfl_decompressor));
    bool ok = raw && codec;
    if(ok) {
      tinfl_init(codec);
      size_t in = r.packed, n = r.size;
      ok = tinfl_decompress(codec, basemap::data + r.offset, &in, raw, raw, &n, TINFL_FLAG_PARSE_ZLIB_HEADER | TINFL_FLAG_USING_NON_WRAPPING_OUTPUT_BUF) == TINFL_STATUS_DONE && n == r.size;
    }
    free(codec);
    uint32_t count = 0;
    for(uint32_t i = 0; ok && i + 4 <= r.size; i += 4) {
      unsigned run = raw[i] | unsigned(raw[i + 1]) << 8;
      uint16_t color = raw[i + 2] | uint16_t(raw[i + 3]) << 8;
      ok = run && count + run <= Pixels;
      while(ok && run--) pixels[count++] = color;
    }
    free(raw);
    return ok && count == Pixels;
  }
  return false;
}
#else
bool baseTile(int, int, int, uint16_t*) { return false; }
#endif
String path(int z, int x, int y) { return "/meshmesh/maps/" + String(z) + "/" + String(x) + "_" + String(y) + ".mmt"; }
double px(double lon, int z) { return (lon + 180) / 360 * (256UL << z); }
double py(double lat, int z) {
  double r = constrain(lat, -85.05112878, 85.05112878) * M_PI / 180;
  return (1 - log(tan(r) + 1 / cos(r)) / M_PI) / 2 * (256UL << z);
}
}
void Maps::begin() {
#if !defined(MM_COMPACT)
  available = hardware.sdOk;
  // The last view the user chose (or the IP location) opens the map without any preloaded area.
  Preferences p;
  if(p.begin("mm-map", true)) {
    double lat = p.getDouble("lat", NAN), lon = p.getDouble("lon", NAN);
    int z = p.getUChar("z", 0);
    p.end();
    if(isfinite(lat) && isfinite(lon) && fabs(lat) <= 85.05112878 && fabs(lon) <= 180 && z >= MinZoom && z <= MaxZoom) {
      latitude = lat;
      longitude = lon;
      zoom = z;
      haveCenter = true;
    }
  }
  if(!haveCenter) guess();
#endif
  if(!available) return;
  SD.mkdir("/meshmesh");
  SD.mkdir("/meshmesh/maps");
  SD.mkdir("/meshmesh/maps/areas");
  if(!SD.exists("/meshmesh/maps/area.json") && SD.exists("/meshmesh/maps/area.json.old")) SD.rename("/meshmesh/maps/area.json.old", "/meshmesh/maps/area.json");
  File f = SD.open("/meshmesh/maps/area.json");
  if(f) {
    JsonDocument d;
    if(!deserializeJson(d, f)) {
      double lat = d["latitude"] | 0.0, lon = d["longitude"] | 0.0;
      int z = d["default_zoom"] | 15;
      if(isfinite(lat) && isfinite(lon) && fabs(lat) <= 85.05112878 && fabs(lon) <= 180 && z >= 10 && z <= 17) {
        if(!haveCenter || guessed) {
          latitude = lat;
          longitude = lon;
          haveCenter = true;
          guessed = false;
          zoom = z;
        }
        title = d["name"] | "Offline map";
        tileCount = d["tiles"] | 0;
        readBounds(d.as<JsonVariantConst>());
      }
    }
    f.close();
  }
}
void Maps::center(double lat, double lon) {
  if(!isfinite(lat) || !isfinite(lon) || fabs(lat) > 85.05112878 || fabs(lon) > 180) return;
  latitude = lat;
  longitude = lon;
  haveCenter = true;
  guessed = false;
  dirty = true;
}
// Without a saved view: the whole Netherlands at zoom 6, on the base map in flash when there is no SD or Wi-Fi.
void Maps::guess() {
  latitude = 52.2;
  longitude = 5.3;
  haveCenter = guessed = true;
  dirty = true;
}
void Maps::pan(int dx, int dy) {
  if(!haveCenter) return;
  follow = false;
  double scale = 256UL << zoom;
  double x = fmod(px(longitude, zoom) + dx + scale, scale), y = constrain(py(latitude, zoom) + dy, 0.0, scale);
  center(atan(sinh(M_PI * (1 - 2 * y / scale))) * 180 / M_PI, x / scale * 360 - 180);
  markView();
}
void Maps::changeZoom(int delta) {
  zoom = constrain(int(zoom) + delta, MinZoom, MaxZoom);
  dirty = true;
  markView();
}
void Maps::readBounds(JsonVariantConst d) {
  JsonArrayConst b = d["bounds"];
  haveBounds = b.size() == 4;
  for(int i = 0; i < 4 && haveBounds; i++) {
    bounds[i] = b[i] | NAN;
    haveBounds = isfinite(bounds[i]);
  }
}
bool Maps::inArea() const { return title.length() && (!haveBounds || (latitude >= bounds[0] && latitude <= bounds[2] && longitude >= bounds[1] && longitude <= bounds[3])); }
void Maps::markView() {
  viewChanged = true;
  viewChangedAt = millis();
}
// Written only after the view settles: NVS wear stays low while panning.
void Maps::saveView() {
  viewChanged = false;
  Preferences p;
  if(p.begin("mm-map", false)) {
    p.putDouble("lat", latitude);
    p.putDouble("lon", longitude);
    p.putUChar("z", zoom);
    p.end();
  }
}
bool Maps::recentlyFailed(int z, int x, int y) {
  for(auto& f : failed)
    if(f.z == z && f.x == x && f.y == y && millis() - f.at < 60000) return true;
  return false;
}
void Maps::invalidate() {
  if(input) input.close();
  loading = -1;
  prefetching = false;
  wantCount = 0;
  for(auto& t : tiles) {
    t.z = -1;
    t.ready = t.missing = t.fetch = false;
  }
  for(auto& a : absent) a.z = -1;
  dirty = true;
}
bool Maps::isAbsent(int z, int x, int y) const {
  for(auto& a : absent)
    if(a.z == z && a.x == x && a.y == y) return true;
  return false;
}
void Maps::forgetAbsent(int z, int x, int y) {
  for(auto& a : absent)
    if(a.z == z && a.x == x && a.y == y) a.z = -1;
}
// A tile in memory, read completely (the placeholder's source); keeps it from being the next to go.
const Maps::Tile* Maps::cachedReady(int z, int x, int y) {
  for(auto& t : tiles)
    if(t.z == z && t.x == x && t.y == y && t.ready) {
      t.stamp = millis();
      return &t;
    }
  return nullptr;
}
// ahead: asked for by prefetch(). It keeps the tiles of the view, starts no download and leaves nothing in memory
// for a tile the SD does not have (a frame then still gets the base map or the download).
Maps::Tile* Maps::request(int z, int x, int y, bool ahead) {
  int count = 1 << z;
  if(x < 0 || y < 0 || x >= count || y >= count) return nullptr;
  for(auto& t : tiles)
    if(t.z == z && t.x == x && t.y == y) {
      t.stamp = millis();
      if(!ahead && loading >= 0 && &tiles[loading] == &t) prefetching = false; // the frame needs it now
      return &t;
    }
  if(!ahead && loading >= 0 && prefetching) { // a frame's tile goes first: the prefetch starts again later
    input.close();
    tiles[loading].z = -1;
    loading = -1;
    prefetching = false;
  }
  if(loading >= 0 || output) return nullptr;
  int chosen = -1;
  for(int i = 0; i < CacheTiles; i++)
    if(tiles[i].z < 0) {
      chosen = i;
      break;
    }
  if(chosen < 0)
    for(int i = 0; i < CacheTiles; i++) {
      const Tile& c = tiles[i];
      if(ahead && c.z == viewZ && c.x >= viewX0 && c.x <= viewX1 && c.y >= viewY0 && c.y <= viewY1) continue;
      if(chosen < 0 || int32_t(c.stamp - tiles[chosen].stamp) < 0) chosen = i;
    }
  if(chosen < 0) return nullptr;
  Tile& t = tiles[chosen];
  t.z = z;
  t.x = x;
  t.y = y;
  t.stamp = millis();
  t.ready = t.missing = t.fetch = t.builtin = false;
  if(!t.pixels) t.pixels = (uint16_t*)heap_caps_malloc(Pixels * 2, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
  if(!t.pixels) {
    t.missing = true;
    error = "Map RAM allocation";
    return &t;
  }
  uint8_t h[24];
  tileStart = millis();
  if(available) {
    // Every open searches the zoom's folder, which can hold thousands of tiles: open first, look for the copy an
    // interrupted replacement left only when the tile is not there.
    String target = path(z, x, y);
    input = SD.open(target);
    if(!input && SD.exists(target + ".old") && SD.rename(target + ".old", target)) input = SD.open(target);
  }
  if(!input || input.read(h, 24) != 24 || memcmp(h, "MMT1", 4) || h[4] != z || u32(h + 8) != uint32_t(x) || u32(h + 12) != uint32_t(y) || !u32(h + 16) || u32(h + 16) > Pixels * 4 || u32(h + 16) % 4 || input.size() != 24 + u32(h + 16)) {
    if(input) input.close();
    if(ahead) {
      t.z = -1;
      absent[absentNext] = {z, x, y};
      absentNext = (absentNext + 1) % 32;
      return nullptr;
    }
    // The base map shows at once; online, the OpenStreetMap tile still replaces it (and is cached on the SD).
    t.ready = t.builtin = baseTile(z, x, y, t.pixels);
    if(internet.online() && !recentlyFailed(z, x, y)) t.fetch = true;
    else t.missing = !t.ready;
    return &t;
  }
  fileSize = u32(h + 16);
  expectedCrc = u32(h + 20);
  readSize = loadedPixels = 0;
  readCrc = 0xffffffff;
  openUs = (millis() - tileStart) * 1000;
  readUs = cpuUs = crcUs = passes = 0;
  loading = chosen;
  prefetching = ahead;
  return &t;
}
// While the map is shown and its view is complete, reads one tile ahead at a time: first the ring around the view
// (a pan of a step), then the view one zoom out (zooming out). Only tiles on the SD, never a download.
void Maps::prefetch() {
  if(loading >= 0 || output || wantCount || viewZ < 0 || millis() - drawnAt > 1500 || millis() - viewSetAt < 300) return;
  int count = 1 << viewZ;
  auto tryTile = [&](int z, int x, int y) {
    int n = 1 << z;
    if(x < 0 || y < 0 || x >= n || y >= n || isAbsent(z, x, y)) return false;
    for(auto& t : tiles)
      if(t.z == z && t.x == x && t.y == y) return false;
    request(z, x, y, true);
    return true; // one attempt per pass: a tile the SD lacks costs an open too
  };
  for(int y = viewY0 - 1; y <= viewY1 + 1; y++)
    for(int x = viewX0 - 1; x <= viewX1 + 1; x++) {
      bool inside = x >= viewX0 && x <= viewX1 && y >= viewY0 && y <= viewY1;
      if(!inside && x < count && tryTile(viewZ, x, y)) return;
    }
  if(viewZ > MinZoom)
    for(int y = viewY0 >> 1; y <= viewY1 >> 1; y++)
      for(int x = viewX0 >> 1; x <= viewX1 >> 1; x++)
        if(tryTile(viewZ - 1, x, y)) return;
}
void Maps::tick() {
  if(output && millis() - writeAt > 30000) {
    uploadCancel();
    error = "Map upload timed out";
  }
  static uint32_t gpsAt = 0;
  if(follow && hardware.gpsFix() && millis() - gpsAt > 2000) {
    gpsAt = millis();
    center(hardware.gps.location.lat(), hardware.gps.location.lng());
  }
  if(viewChanged && millis() - viewChangedAt > 10000) saveView();
  cacheTick();
  netTick();
  if(!available) return;
  webTick();
  // The next tile the last frame asked for starts at once, not on the next frame (up to 150 ms later).
  for(unsigned i = 0; loading < 0 && !output && i < wantCount; i++) {
    Tile* t = request(want[i].z, want[i].x, want[i].y);
    if(t && (t->ready || t->missing || t->fetch)) dirty = true;
  }
  if(loading < 0) {
    wantCount = 0;
    prefetch();
    if(loading < 0) return;
  }
  // Storage reads and expansion are bounded in time: the radio gets a turn between batches.
  // Larger reads gain nothing: at 20 MHz the card gives ~1.4 MB/s with 4 KB or 16 KB reads alike.
  const unsigned Chunk = 4096;
  static uint8_t data[Chunk];
  bool bad = false;
  uint32_t began = millis();
  passes++;
  while(!bad && readSize < fileSize && millis() - began < 20) {
    unsigned size = min(uint32_t(Chunk), fileSize - readSize);
    uint32_t at = micros();
    bad = input.read(data, size) != int(size);
    readUs += micros() - at;
    if(bad) break;
    at = micros();
    readCrc = mapCrc(readCrc, data, size);
    crcUs += micros() - at;
    readSize += size;
    uint16_t* pixels = tiles[loading].pixels;
    for(unsigned i = 0; i < size; i += 4) {
      unsigned n = data[i] | unsigned(data[i + 1]) << 8;
      uint16_t color = data[i + 2] | uint16_t(data[i + 3]) << 8;
      if(!n || loadedPixels + n > Pixels) {
        bad = true;
        break;
      }
      uint16_t* p = pixels + loadedPixels;
      loadedPixels += n;
      while(n--) *p++ = color;
    }
    cpuUs += micros() - at;
  }
  if(bad || readSize == fileSize) {
    split[0] = openUs / 1000;
    split[1] = readUs / 1000;
    split[2] = crcUs / 1000;
    split[3] = (cpuUs - crcUs) / 1000;
    split[4] = passes;
    Tile& t = tiles[loading];
    t.ready = !bad && loadedPixels == Pixels && (readCrc ^ 0xffffffff) == expectedCrc;
    t.missing = !t.ready;
    if(!t.ready) error = "Damaged map tile";
    tileMs = millis() - tileStart;
    tileBytes = fileSize;
    tilesRead++;
    if(prefetching) tilesAhead++;
    else dirty = true; // a prefetched tile is not on the screen
    input.close();
    loading = -1;
    prefetching = false;
  }
}
void Maps::draw(int x, int y, int w, int h) {
  visibleTiles = builtinTiles = fetching = 0;
  waiting = false;
  wantCount = 0;
  if(!haveCenter) return;
  int left = floor(px(longitude, zoom) - w / 2), top = floor(py(latitude, zoom) - h / 2);
  int x0 = int(floor(double(left) / 256)), x1 = int(floor(double(left + w - 1) / 256));
  int y0 = int(floor(double(top) / 256)), y1 = int(floor(double(top + h - 1) / 256));
  if(zoom != viewZ || x0 != viewX0 || x1 != viewX1 || y0 != viewY0 || y1 != viewY1) viewSetAt = millis();
  viewZ = zoom, viewX0 = x0, viewX1 = x1, viewY0 = y0, viewY1 = y1;
  drawnAt = millis();
  uint16_t* canvas = hardware.canvas->getBuffer();
  int stride = hardware.canvas->width();
  for(int ty = y0; ty <= y1; ty++)
    for(int tx = x0; tx <= x1; tx++) {
      Tile* t = request(zoom, tx, ty);
      if(!t && wantCount < 6) want[wantCount++] = {zoom, tx, ty}; // another tile is loading: tick() starts this one next
      int sx = max(left, tx * 256), sy = max(top, ty * 256), ex = min(left + w, (tx + 1) * 256), ey = min(top + h, (ty + 1) * 256);
      bool loadingTile = !t || (!t->ready && !t->missing);
      // While a tile loads, the same place from up to three zooms out, if in memory, scaled up (2x, 4x, 8x).
      const Tile* up = nullptr;
      int k = 1;
      for(; loadingTile && !up && k <= 3 && zoom - k >= MinZoom; k++) up = cachedReady(zoom - k, tx >> k, ty >> k);
      k--;
      if(t && t->ready) {
        visibleTiles++;
        if(t->builtin) builtinTiles++;
        for(int row = sy; row < ey; row++) memcpy(canvas + (y + row - top) * stride + x + sx - left, t->pixels + (row - ty * 256) * 256 + sx - tx * 256, (ex - sx) * 2);
      } else if(up) {
        // Tile pixel (u, v) lies at ((tx mod 2^k) * 256 + u) >> k in the ancestor, and the same for rows.
        int ox = (tx & ((1 << k) - 1)) * 256 - tx * 256, oy = (ty & ((1 << k) - 1)) * 256 - ty * 256;
        for(int row = sy; row < ey; row++) {
          uint16_t* out = canvas + (y + row - top) * stride + x + sx - left;
          const uint16_t* in = up->pixels + ((oy + row) >> k) * 256;
          for(int col = sx; col < ex; col++) *out++ = in[(ox + col) >> k];
        }
      } else {
        hardware.canvas->fillRect(x + sx - left, y + sy - top, ex - sx, ey - sy, 0xe73c);
        hardware.canvas->drawRect(x + sx - left, y + sy - top, ex - sx, ey - sy, 0xc618);
      }
      if(loadingTile) waiting = true;
      if(t && t->fetch) fetching++;
    }
  if(waiting && !viewStart) viewStart = millis() | 1;
  if(!waiting && viewStart) {
    viewMs = millis() - viewStart;
    viewStart = 0;
  }
}
String Maps::info() {
  JsonDocument d;
  d["available"] = available;
  d["tiles"] = tileCount;
  d["name"] = title;
  d["latitude"] = latitude;
  d["longitude"] = longitude;
  d["center"] = haveCenter;
  d["zoom"] = zoom;
  d["follow"] = follow;
  d["uploading"] = bool(output);
  d["received"] = writeSize;
  d["expected"] = uploadSize;
  d["error"] = error;
  d["compressed_upload"] = true;
  d["online"] = internet.online();
  d["fetching"] = fetching;
  d["located"] = located;
  d["min_zoom"] = MinZoom;
  d["max_zoom"] = MaxZoom;
  unsigned ready = 0;
  for(auto& t : tiles)
    if(t.ready) ready++;
  d["cached"] = ready;
  d["tile_ms"] = tileMs;
  d["tile_bytes"] = tileBytes;
  d["view_ms"] = viewMs;
  d["tiles_read"] = tilesRead;
  d["tiles_ahead"] = tilesAhead;
  JsonArray parts = d["tile_split"].to<JsonArray>(); // open, read, CRC, unpack ms; loop passes
  for(auto v : split) parts.add(v);
  if(available) {
    d["sd_total"] = double(SD.totalBytes());
    d["sd_used"] = double(SD.usedBytes());
  }
  String s;
  serializeJson(d, s);
  return s;
}
File Maps::openTile(unsigned z, uint32_t x, uint32_t y) {
  if(!available || z < MinZoom || z > MaxZoom || x >= 1UL << z || y >= 1UL << z) return File();
  return SD.open(path(z, x, y));
}
bool Maps::uploadBegin(unsigned z, uint32_t x, uint32_t y, uint32_t size, uint32_t crc) {
  if(!available || z < 10 || z > 17 || x >= (1UL << z) || y >= (1UL << z) || !size || size > Pixels * 4 || size % 4) {
    error = "Invalid map tile or SD unavailable";
    return false;
  }
  if(output) {
    error = "Map upload already active";
    return false;
  }
  if(SD.totalBytes() - SD.usedBytes() < size + 8192) {
    error = "SD full";
    return false;
  }
  if(input) {
    input.close();
    loading = -1;
    invalidate();
  }
  SD.mkdir("/meshmesh/maps/" + String(z));
  forgetAbsent(z, x, y);
  destination = path(z, x, y);
  SD.remove(destination + ".part");
  output = SD.open(destination + ".part", FILE_WRITE);
  if(!output) {
    error = "Cannot create map tile";
    return false;
  }
  uint8_t h[24] = {};
  memcpy(h, "MMT1", 4);
  h[4] = z;
  put32(h + 8, x);
  put32(h + 12, y);
  put32(h + 16, size);
  put32(h + 20, crc);
  if(output.write(h, 24) != 24) {
    uploadCancel();
    error = "SD write error";
    return false;
  }
  uploadBuffer = (uint8_t*)heap_caps_malloc(size, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
  if(!uploadBuffer) {
    uploadCancel();
    error = "Map upload RAM allocation";
    return false;
  }
  compressed = false;
  uploadSize = size;
  writeSize = writePixels = 0;
  writeExpected = size;
  writeExpectedCrc = crc;
  writeCrc = 0xffffffff;
  writeAt = millis();
  error = "";
  return true;
}
bool Maps::uploadCompressedBegin(unsigned z, uint32_t x, uint32_t y, uint32_t size, uint32_t crc, uint32_t packedSize) {
  if(!packedSize || packedSize > 262400) {
    error = "Invalid compressed tile size";
    return false;
  }
  if(!uploadBegin(z, x, y, size, crc)) return false;
  free(uploadBuffer);
  uploadBuffer = (uint8_t*)heap_caps_malloc(packedSize, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
  if(!uploadBuffer) {
    uploadCancel();
    error = "Compressed upload RAM allocation";
    return false;
  }
  compressed = true;
  uploadSize = packedSize;
  return true;
}
bool Maps::uploadChunk(const uint8_t* bytes, size_t size) {
  if(!output || !uploadBuffer || !size || (!compressed && size % 4) || size > 2048 || writeSize + size > uploadSize) {
    error = "Invalid map chunk";
    return false;
  }
  if(!compressed) {
    uint32_t pixels = writePixels;
    for(unsigned i = 0; i < size; i += 4) {
      unsigned n = bytes[i] | unsigned(bytes[i + 1]) << 8;
      if(!n || pixels + n > Pixels) {
        uploadCancel();
        error = "Invalid RLE pixels";
        return false;
      }
      pixels += n;
    }
    writePixels = pixels;
    writeCrc = mapCrc(writeCrc, bytes, size);
  }
  memcpy(uploadBuffer + writeSize, bytes, size);
  writeSize += size;
  writeAt = millis();
  return true;
}
bool Maps::uploadFinish() {
  if(!output) {
    error = "No map upload";
    return false;
  }
  if(writeSize != uploadSize) {
    uploadCancel();
    error = "Incomplete map transfer";
    return false;
  }
  if(compressed) {
    uint8_t* raw = (uint8_t*)heap_caps_malloc(writeExpected, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    auto* codec = (tinfl_decompressor*)malloc(sizeof(tinfl_decompressor));
    if(!raw || !codec) {
      free(raw);
      free(codec);
      uploadCancel();
      error = "Map decompression RAM allocation";
      return false;
    }
    // The miniz state exceeds the Arduino loop stack; keep it on the heap.
    tinfl_init(codec);
    size_t inSize = uploadSize, n = writeExpected;
    tinfl_status result = tinfl_decompress(codec, uploadBuffer, &inSize, raw, raw, &n, TINFL_FLAG_PARSE_ZLIB_HEADER | TINFL_FLAG_USING_NON_WRAPPING_OUTPUT_BUF);
    free(codec);
    free(uploadBuffer);
    uploadBuffer = raw;
    compressed = false;
    writePixels = 0;
    if(result != TINFL_STATUS_DONE || inSize != uploadSize || n != writeExpected) {
      uploadCancel();
      error = "Invalid compressed map";
      return false;
    }
    for(unsigned i = 0; i < n; i += 4) {
      unsigned run = raw[i] | unsigned(raw[i + 1]) << 8;
      if(!run || writePixels + run > Pixels) {
        uploadCancel();
        error = "Invalid decompressed RLE";
        return false;
      }
      writePixels += run;
    }
    writeCrc = mapCrc(0xffffffff, raw, n);
    writeSize = n;
    uploadSize = n;
  }
  if(writePixels != Pixels || writeSize != writeExpected || (writeCrc ^ 0xffffffff) != writeExpectedCrc) {
    uploadCancel();
    error = "Incomplete map tile or CRC mismatch";
    return false;
  }
  if(output.write(uploadBuffer, writeExpected) != writeExpected) {
    uploadCancel();
    error = "SD map write error";
    return false;
  }
  free(uploadBuffer);
  uploadBuffer = nullptr;
  output.flush();
  output.close();
  // FAT rename cannot replace. Keep the previous complete tile until the new one is verified.
  String old = destination + ".old";
  SD.remove(old);
  bool previous = SD.exists(destination);
  if(previous && !SD.rename(destination, old)) {
    SD.remove(destination + ".part");
    error = "Map replace failed";
    return false;
  }
  if(!SD.rename(destination + ".part", destination)) {
    if(previous) SD.rename(old, destination);
    error = "Map commit failed";
    return false;
  }
  SD.remove(old);
  invalidate();
  webStale = true;
  error = "";
  return true;
}
void Maps::uploadCancel() {
  if(output) {
    output.close();
    SD.remove(destination + ".part");
  }
  if(uploadBuffer) free(uploadBuffer);
  uploadBuffer = nullptr;
  compressed = false;
  writeSize = 0;
}
bool Maps::saveManifest(const String& value) {
  JsonDocument d;
  if(!available || output || deserializeJson(d, value) || !d.is<JsonObject>() || !d["latitude"].is<double>() || !d["longitude"].is<double>() || !d["tiles"].is<unsigned>() || !d["name"].is<const char*>()) {
    error = "Invalid map manifest";
    return false;
  }
  double lat = d["latitude"], lon = d["longitude"];
  unsigned z = d["default_zoom"] | 15;
  const char* name = d["name"];
  if(!isfinite(lat) || !isfinite(lon) || fabs(lat) > 85.05112878 || fabs(lon) > 180 || z < 10 || z > 17 || !strlen(name) || strlen(name) > 96 || !wire::validUtf8((const uint8_t*)name, strlen(name))) {
    error = "Invalid map bounds or name";
    return false;
  }
  String p = "/meshmesh/maps/area.json";
  SD.remove(p + ".part");
  File f = SD.open(p + ".part", FILE_WRITE);
  if(!f) {
    error = "Cannot save map manifest";
    return false;
  }
  bool ok = f.print(value) == value.length();
  f.flush();
  f.close();
  if(!ok) {
    SD.remove(p + ".part");
    return false;
  }
  SD.remove(p + ".old");
  bool previous = SD.exists(p);
  if(previous && !SD.rename(p, p + ".old")) return false;
  if(!SD.rename(p + ".part", p)) {
    if(previous) SD.rename(p + ".old", p);
    return false;
  }
  SD.remove(p + ".old");
  String identity = d["name"].as<String>() + String(lat, 5) + String(lon, 5) + String(z);
  char id[9];
  snprintf(id, sizeof(id), "%08lx", (unsigned long)(mapCrc(0xffffffff, (const uint8_t*)identity.c_str(), identity.length()) ^ 0xffffffff));
  String catalog = "/meshmesh/maps/areas/" + String(id) + ".json";
  SD.remove(catalog + ".part");
  File entry = SD.open(catalog + ".part", FILE_WRITE);
  if(entry) {
    entry.print(value);
    entry.close();
    SD.remove(catalog);
    SD.rename(catalog + ".part", catalog);
  }
  webStale = true;
  title = d["name"].as<String>();
  tileCount = d["tiles"];
  readBounds(d.as<JsonVariantConst>());
  zoom = z;
  center(lat, lon);
  follow = false;
  markView();
  error = "";
  return true;
}
String Maps::areas() {
  JsonDocument d;
  JsonArray list = d.to<JsonArray>();
  if(!webCounting) boxCount = 0;
  if(available) {
    File dir = SD.open("/meshmesh/maps/areas");
    for(File f = dir.openNextFile(); f && list.size() < MaxAreas; f = dir.openNextFile()) {
      String name = f.name();
      if(name.endsWith(".json")) {
        JsonDocument area;
        if(!deserializeJson(area, f)) {
          JsonObject j = list.add<JsonObject>();
          j["id"] = name.substring(name.lastIndexOf('/') + 1, name.length() - 5);
          j["name"] = area["name"];
          j["latitude"] = area["latitude"];
          j["longitude"] = area["longitude"];
          j["zoom"] = area["default_zoom"];
          j["tiles"] = area["tiles"];
          JsonArrayConst b = area["bounds"];
          if(!webCounting && b.size() == 4) {
            Box& box = boxes[boxCount++];
            box.zooms = 0;
            for(int z : area["zooms"].as<JsonArrayConst>())
              if(z >= 0 && z <= MaxZoom) box.zooms |= 1UL << z;
            const double last = (1UL << MaxZoom) - 1;
            box.y1 = constrain(py(b[0] | 0.0, MaxZoom) / 256, 0.0, last);
            box.x0 = constrain(px(b[1] | 0.0, MaxZoom) / 256, 0.0, last);
            box.y0 = constrain(py(b[2] | 0.0, MaxZoom) / 256, 0.0, last);
            box.x1 = constrain(px(b[3] | 0.0, MaxZoom) / 256, 0.0, last);
          }
        }
      }
      f.close();
    }
    dir.close();
    if(webStale && !webCounting && (webCount = new(std::nothrow) WebCount)) {
      webStale = false;
      webCounting = true;
    }
    if(webTiles || webCounting) {
      JsonObject j = list.add<JsonObject>();
      j["id"] = "web";
      j["name"] = "Loaded over Wi-Fi";
      j["tiles"] = webTiles;
      j["min_zoom"] = webMinZoom;
      j["max_zoom"] = webMaxZoom;
      j["counting"] = webCounting;
    }
  }
  String s;
  serializeJson(d, s);
  return s;
}
bool Maps::webTile(int z, uint32_t x, uint32_t y) const {
  const int up = MaxZoom - z;
  const uint32_t x0 = x << up, y0 = y << up, span = (1UL << up) - 1;
  for(unsigned i = 0; i < boxCount; i++) {
    const Box& b = boxes[i];
    if(b.zooms >> z & 1 && x0 <= b.x1 && x0 + span >= b.x0 && y0 <= b.y1 && y0 + span >= b.y0) return false;
  }
  return true;
}
void Maps::webAdd(int z, uint32_t x, uint32_t y) {
  WebCount& c = *webCount;
  if(!c.tiles++) c.maxZoom = z; // from the highest zoom down
  c.minZoom = z;
  int parent = min(z, 10);
  uint32_t px = x >> (z - parent), py = y >> (z - parent);
  Place* p = nullptr;
  for(unsigned i = 0; i < c.placeCount && !p; i++)
    if(c.places[i].parent == parent && c.places[i].x == px && c.places[i].y == py) p = &c.places[i];
  if(!p) {
    if(c.placeCount == sizeof c.places / sizeof c.places[0]) return;
    p = &c.places[c.placeCount++];
    *p = {};
    p->x = px;
    p->y = py;
    p->parent = parent;
  }
  if(p->zoom != z) {
    p->zoom = z;
    p->zoomCount = 0;
    p->sumX = p->sumY = 0;
  }
  p->count++;
  p->zoomCount++;
  p->sumX += x;
  p->sumY += y;
  // A tile that exists and lies near the middle: the mean itself can fall between two spots.
  double mx = p->sumX / p->zoomCount, my = p->sumY / p->zoomCount;
  if(p->zoomCount == 1 || hypot(x - mx, y - my) < hypot(p->tileX - mx, p->tileY - my)) {
    p->tileX = x;
    p->tileY = y;
  }
  if(p->zoomCount > p->bestCount) {
    p->bestCount = p->zoomCount;
    p->bestZoom = z;
    p->bestX = p->tileX;
    p->bestY = p->tileY;
  }
}
// Lists the zoom folders for at most 15 ms a pass, without opening the tiles; waits while a tile is read or written.
void Maps::webTick() {
  if(!webCounting || loading >= 0 || output || cacheOut) return;
  WebCount& c = *webCount;
  uint32_t began = millis();
  while(c.zoom >= MinZoom && millis() - began < 15) {
    if(!c.dir) {
      c.dir = SD.open("/meshmesh/maps/" + String(c.zoom));
      if(!c.dir || !c.dir.isDirectory()) {
        c.dir.close();
        c.zoom--;
      }
      continue;
    }
    String name = c.dir.getNextFileName();
    if(!name.length()) {
      c.dir.close();
      c.zoom--;
      continue;
    }
    unsigned x, y;
    int end = 0;
    const char* file = name.c_str() + name.lastIndexOf('/') + 1;
    if(sscanf(file, "%u_%u.mmt%n", &x, &y, &end) == 2 && end && !file[end] && !(x >> c.zoom) && !(y >> c.zoom) && webTile(c.zoom, x, y)) webAdd(c.zoom, x, y);
  }
  if(c.zoom >= MinZoom) return;
  webTiles = c.tiles;
  webMinZoom = c.minZoom;
  webMaxZoom = c.maxZoom;
  const Place* best = nullptr;
  for(unsigned i = 0; i < c.placeCount; i++)
    if(!best || c.places[i].count > best->count) best = &c.places[i];
  if(best) {
    webZoom = best->bestZoom;
    webX = best->bestX;
    webY = best->bestY;
  }
  delete webCount;
  webCount = nullptr;
  webCounting = false;
  dirty = true;
}
bool Maps::selectArea(const String& id) {
  if(id == "web") { // the view stays where it shows such a tile already, else it goes to where most of them are
    if(!webTiles) return false;
    uint32_t x = px(longitude, zoom) / 256, y = py(latitude, zoom) / 256;
    if(!haveCenter || !webTile(zoom, x, y) || !SD.exists(path(zoom, x, y))) {
      double n = 1UL << webZoom;
      zoom = webZoom;
      center(atan(sinh(M_PI * (1 - 2 * (webY + 0.5) / n))) * 180 / M_PI, (webX + 0.5) / n * 360 - 180);
    }
    follow = false;
    markView();
    return true;
  }
  if(id.length() != 8) return false;
  for(char c : id)
    if(!isxdigit(c)) return false;
  File f = SD.open("/meshmesh/maps/areas/" + id + ".json");
  if(!f) return false;
  String value = f.readString();
  f.close();
  return saveManifest(value);
}
String Maps::command(const String& line) {
  if(line == "map info") return info();
  if(line == "map areas") return areas();
  // Drops the tiles in memory: the view reads them again (timing checks).
  if(line == "map reload") {
    if(output) return "ERR map upload active";
    invalidate();
    viewStart = 0;
    return "OK map tiles dropped";
  }
  // Forget the view: GPS or, online, the IP location centres the map again.
  if(line == "map locate") {
    guess();
    located = false;
    locateAt = 0;
    follow = true;
    dirty = true;
    return internet.online() ? "OK locating by IP" : "OK waiting for GPS or internet";
  }
  if(line.startsWith("map forget ")) {
    String id = line.substring(11);
    if(!available || id.length() != 8 || output) return "ERR map catalog busy or invalid ID";
    for(char c : id)
      if(!isxdigit(c)) return "ERR map ID";
    webStale = true; // its tiles stay on the SD, outside every saved area now
    return SD.remove("/meshmesh/maps/areas/" + id + ".json") ? "OK map catalog entry removed" : "ERR map entry not found";
  }
  if(line.startsWith("map has ")) {
    unsigned z, x, y, size, crc;
    if(sscanf(line.c_str(), "map has %u %u %u %u %u", &z, &x, &y, &size, &crc) != 5) return "ERR map has fields";
    File f = openTile(z, x, y);
    uint8_t h[24];
    bool ok = f && f.read(h, 24) == 24 && !memcmp(h, "MMT1", 4) && h[4] == z && u32(h + 8) == x && u32(h + 12) == y && u32(h + 16) == size && u32(h + 20) == crc && f.size() == 24 + size;
    if(f) f.close();
    return ok ? "OK map tile exists" : "OK map tile missing";
  }
  // A saved tile file in parts for the app over USB or BLE: "OK tile SIZE OFFSET BASE64".
  if(line.startsWith("map tile ")) {
    unsigned z, x, y, offset, length = 4096;
    int n = sscanf(line.c_str(), "map tile %u %u %u %u %u", &z, &x, &y, &offset, &length);
    if(n < 4 || !length || length > 6144) return "ERR map tile Z X Y OFFSET [LENGTH 1..6144]";
    File f = openTile(z, x, y);
    if(!f) return "ERR map tile not saved";
    uint32_t size = f.size();
    if(offset > size) {
      f.close();
      return "ERR map tile offset";
    }
    length = min<uint32_t>(length, size - offset);
    size_t room = (length + 2) / 3 * 4 + 1, written = 0;
    uint8_t* raw = (uint8_t*)malloc(length + 1);
    char* text = (char*)malloc(room);
    bool ok = raw && text && f.seek(offset) && f.read(raw, length) == length && !mbedtls_base64_encode((uint8_t*)text, room, &written, raw, length);
    f.close();
    String reply;
    if(ok) {
      text[written] = 0;
      reply = "OK tile " + String(size) + " " + String(offset) + " " + text;
    }
    free(raw);
    free(text);
    return ok ? reply : "ERR map tile read";
  }
  if(line.startsWith("map select ")) return selectArea(line.substring(11)) ? "OK map area selected" : "ERR map area not found";
  if(line == "map cancel") {
    uploadCancel();
    return "OK map upload cancelled";
  }
  if(line == "map finish") return uploadFinish() ? "OK map tile saved" : "ERR " + error;
  if(line.startsWith("map zbegin ")) {
    JsonDocument d;
    if(deserializeJson(d, line.substring(11)) || !d["z"].is<unsigned>() || !d["x"].is<uint32_t>() || !d["y"].is<uint32_t>() || !d["size"].is<uint32_t>() || !d["crc"].is<uint32_t>() || !d["packed_size"].is<uint32_t>()) return "ERR compressed map JSON";
    return uploadCompressedBegin(d["z"], d["x"], d["y"], d["size"], d["crc"], d["packed_size"]) ? "OK compressed map started" : "ERR " + error;
  }
  if(line.startsWith("map begin ")) {
    JsonDocument d;
    if(deserializeJson(d, line.substring(10)) || !d["z"].is<unsigned>() || !d["x"].is<uint32_t>() || !d["y"].is<uint32_t>() || !d["size"].is<uint32_t>() || !d["crc"].is<uint32_t>()) return "ERR map begin JSON";
    return uploadBegin(d["z"], d["x"], d["y"], d["size"], d["crc"]) ? "OK map upload started" : "ERR " + error;
  }
  if(line.startsWith("map chunk ")) {
    String text = line.substring(10);
    uint8_t bytes[640];
    size_t n = 0;
    if(mbedtls_base64_decode(bytes, sizeof(bytes), &n, (const uint8_t*)text.c_str(), text.length())) return "ERR map base64";
    return uploadChunk(bytes, n) ? "OK map chunk" : "ERR " + error;
  }
  if(line.startsWith("map manifest ")) return saveManifest(line.substring(13)) ? "OK map area saved" : "ERR " + error;
  if(line.startsWith("map view ")) {
    JsonDocument d;
    if(deserializeJson(d, line.substring(9)) || !d.is<JsonObject>()) return "ERR map view JSON";
    for(JsonPairConst pair : d.as<JsonObjectConst>()) {
      String k = pair.key().c_str();
      if(k != "latitude" && k != "longitude" && k != "zoom" && k != "follow") return "ERR unknown map view setting";
    }
    bool location = !d["latitude"].isUnbound() || !d["longitude"].isUnbound();
    double lat = latitude, lon = longitude;
    int z = zoom;
    bool track = follow;
    if(location) {
      if(!d["latitude"].is<double>() || !d["longitude"].is<double>()) return "ERR map coordinates";
      lat = d["latitude"];
      lon = d["longitude"];
      if(!isfinite(lat) || !isfinite(lon) || fabs(lat) > 85.05112878 || fabs(lon) > 180) return "ERR map coordinates";
    }
    if(!d["zoom"].isUnbound()) {
      if(!d["zoom"].is<int>()) return "ERR map zoom integer";
      z = d["zoom"];
      if(z < MinZoom || z > MaxZoom) return "ERR map zoom 3..18";
    }
    if(!d["follow"].isUnbound()) {
      if(!d["follow"].is<bool>()) return "ERR map follow boolean";
      track = d["follow"];
    }
    if(location) center(lat, lon);
    zoom = z;
    follow = track;
    dirty = true;
    markView();
    return "OK map view";
  }
  return "ERR unknown map command";
}
// Web tiles: the worker downloads and decodes; the loop shows the tile at once and
// writes the same MMT1 file an upload would, in 4 KB steps so LoRa keeps its turn.
void Maps::netTick() {
#if !defined(MM_COMPACT)
  bool on = internet.online();
  if(on != wasOnline) {
    wasOnline = on;
    for(auto& t : tiles) {
      if(on && (t.missing || t.builtin)) t.z = -1;
      if(!on && t.fetch) {
        t.fetch = false;
        t.missing = !t.ready;
      }
    }
    dirty = true;
  }
  if(!cacheOut) {
    int z, x, y;
    const uint16_t* pixels;
    double lat, lon;
    switch(internet.result(z, x, y, pixels, lat, lon)) {
    case Internet::TileOk:
      for(auto& t : tiles)
        if(t.z == z && t.x == x && t.y == y && t.pixels) {
          memcpy(t.pixels, pixels, Pixels * 2);
          t.ready = true;
          t.fetch = t.missing = t.builtin = false;
          dirty = true;
        }
      if(available) cacheBegin(z, x, y, pixels);
      internet.release();
      break;
    case Internet::TileFailed:
      failed[failedNext] = {z, x, y, millis()};
      failedNext = (failedNext + 1) % 16;
      for(auto& t : tiles)
        if(t.z == z && t.x == x && t.y == y && t.fetch) {
          t.fetch = false;
          t.missing = !t.ready;
          dirty = true;
        }
      internet.release();
      break;
    case Internet::Located:
      // City-level only: GPS replaces it as soon as there is a fix.
      if(!haveCenter || guessed) {
        if(!haveCenter) zoom = 12;
        center(lat, lon);
        located = true;
        markView();
      }
      internet.release();
      break;
    case Internet::LocateFailed: internet.release(); break;
    default: break;
    }
  }
  if(!on || !internet.idle()) return;
  if(!haveCenter || guessed) {
    if(!locateAt || millis() - locateAt > 300000) {
      locateAt = millis();
      internet.locate();
      return;
    }
    if(!haveCenter) return;
  }
  Tile* next = nullptr;
  for(auto& t : tiles)
    if(t.fetch && t.z == zoom && millis() - t.stamp < 3000 && (!next || int32_t(t.stamp - next->stamp) > 0)) next = &t;
  if(next) internet.fetchTile(next->z, next->x, next->y);
#endif
}
void Maps::cacheBegin(int z, int x, int y, const uint16_t* pixels) {
  if(output) return;
  if(!cacheBuffer) cacheBuffer = (uint8_t*)heap_caps_malloc(Pixels * 4, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
  if(!cacheBuffer) return;
  uint32_t n = 0;
  for(uint32_t i = 0; i < Pixels;) {
    uint16_t c = pixels[i];
    uint32_t run = 1;
    while(i + run < Pixels && run < 65535 && pixels[i + run] == c) run++;
    cacheBuffer[n] = run;
    cacheBuffer[n + 1] = run >> 8;
    cacheBuffer[n + 2] = c;
    cacheBuffer[n + 3] = c >> 8;
    n += 4;
    i += run;
  }
  // Free space is slow to compute on a large FAT volume: refresh it once a minute.
  if(!freeAt || millis() - freeAt > 60000) {
    freeAt = millis();
    freeBytes = SD.totalBytes() - SD.usedBytes();
  }
  if(freeBytes < n + 65536) {
    error = "SD full: web tiles not cached";
    return;
  }
  SD.mkdir("/meshmesh/maps/" + String(z));
  forgetAbsent(z, x, y);
  cacheTarget = path(z, x, y);
  SD.remove(cacheTarget + ".part");
  cacheOut = SD.open(cacheTarget + ".part", FILE_WRITE);
  if(!cacheOut) return;
  uint8_t h[24] = {};
  memcpy(h, "MMT1", 4);
  h[4] = z;
  put32(h + 8, x);
  put32(h + 12, y);
  put32(h + 16, n);
  put32(h + 20, mapCrc(0xffffffff, cacheBuffer, n) ^ 0xffffffff);
  if(cacheOut.write(h, 24) != 24) {
    cacheOut.close();
    SD.remove(cacheTarget + ".part");
    return;
  }
  cacheSize = n;
  cacheAt = 0;
  freeBytes -= n + 24;
}
void Maps::cacheTick() {
  if(!cacheOut) return;
  uint32_t n = min<uint32_t>(4096, cacheSize - cacheAt);
  if(n && cacheOut.write(cacheBuffer + cacheAt, n) != n) {
    cacheOut.close();
    SD.remove(cacheTarget + ".part");
    error = "SD cache write error";
    return;
  }
  cacheAt += n;
  if(cacheAt < cacheSize) return;
  cacheOut.flush();
  cacheOut.close();
  // Same replacement order as uploads: the previous complete tile survives a power cut.
  String old = cacheTarget + ".old";
  SD.remove(old);
  bool previous = SD.exists(cacheTarget);
  if(previous && !SD.rename(cacheTarget, old)) {
    SD.remove(cacheTarget + ".part");
    return;
  }
  if(!SD.rename(cacheTarget + ".part", cacheTarget)) {
    if(previous) SD.rename(old, cacheTarget);
    return;
  }
  SD.remove(old);
  webStale = true;
}
