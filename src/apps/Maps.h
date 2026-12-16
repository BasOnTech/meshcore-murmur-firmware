#pragma once
#include <Arduino.h>
#include <ArduinoJson.h>
#include <FS.h>
class Maps {
 public:
  bool available = false, dirty = false, follow = true, haveCenter = false;
  uint8_t zoom = 6; // without a saved view or a package: about 480 x 290 km on the M9, the whole Netherlands
  double latitude = 0, longitude = 0;
  String title = "", error = "";
  uint32_t tileCount = 0;
  unsigned visibleTiles = 0, builtinTiles = 0, fetching = 0;
  bool waiting = false, located = false;
  // Timing of the last tile read from the SD and of the last view that waited for tiles (map info).
  uint32_t tileMs = 0, tileBytes = 0, viewMs = 0, tilesRead = 0, tilesAhead = 0; // tilesAhead: read by prefetch
  uint32_t waitedMs() const { return viewStart ? millis() - viewStart : 0; } // how long the current view has waited
  bool reading() const { return (loading >= 0 && !prefetching) || wantCount; } // tiles of the last frame are still being read
  bool busy() const { return loading >= 0 || wantCount; }                          // reading, a prefetch included
  static const int MinZoom = 3, MaxZoom = 18;
  void begin();
  void tick();
  void draw(int x, int y, int w, int h);
  void center(double lat, double lon);
  void pan(int dx, int dy);
  void changeZoom(int delta);
  bool inArea() const; // the view centre lies inside the active offline area
  String info();
  String command(const String& line);
  File openTile(unsigned z, uint32_t x, uint32_t y);
  String areas();
  bool selectArea(const String& id); // "web": the tiles loaded over Wi-Fi
  // The tiles on the SD outside every saved area: those the map loaded over Wi-Fi. areas() starts the count when the
  // SD changed since the last one; it runs in slices of tick().
  unsigned webTiles = 0;
  uint8_t webMinZoom = 0, webMaxZoom = 0;
  bool webCounting = false;
  bool uploadBegin(unsigned z, uint32_t x, uint32_t y, uint32_t size, uint32_t crc);
  bool uploadCompressedBegin(unsigned z, uint32_t x, uint32_t y, uint32_t size, uint32_t crc, uint32_t packedSize);
  bool uploadChunk(const uint8_t* bytes, size_t size);
  bool uploadFinish();
  void uploadCancel();
  bool saveManifest(const String& value);

 private:
  static const int MaxAreas = 24;
  // A saved area: its zooms (a bit each) and its tiles at zoom 18.
  struct Box {
    uint32_t zooms, x0, x1, y0, y1;
  } boxes[MaxAreas];
  unsigned boxCount = 0;
  bool webTile(int z, uint32_t x, uint32_t y) const;
  // Where the tiles loaded over Wi-Fi are: counted per zoom 10 tile, with a tile near the middle of its fullest zoom.
  struct Place {
    uint32_t x, y, zoomCount, bestCount, tileX, tileY, bestX, bestY;
    double sumX, sumY;
    uint32_t count;
    uint8_t parent, zoom, bestZoom;
  };
  struct WebCount {
    File dir;
    int zoom = MaxZoom;
    unsigned tiles = 0, minZoom = 0, maxZoom = 0, placeCount = 0;
    Place places[32];
  }* webCount = nullptr;
  bool webStale = true;
  int webZoom = 0;
  uint32_t webX = 0, webY = 0; // the tile "web" opens the map on
  void webTick();
  void webAdd(int z, uint32_t x, uint32_t y);
  // fetch: absent on SD, waiting for the internet worker. 24 tiles of 128 KB in PSRAM, allocated as the map uses
  // them: a view (up to 6) with the ring around it and the view one zoom out, which prefetch() reads ahead.
  static const int CacheTiles = 24;
  struct Tile {
    int z = -1, x = -1, y = -1;
    uint16_t* pixels = nullptr;
    uint32_t stamp = 0;
    bool ready = false, missing = false, fetch = false, builtin = false; // builtin: from the base map in flash
  } tiles[CacheTiles];
  // The tiles of the last frame (zoom, columns, rows) and since when; prefetch reads around them.
  int viewZ = -1, viewX0 = 0, viewX1 = -1, viewY0 = 0, viewY1 = -1;
  uint32_t viewSetAt = 0, drawnAt = 0;
  bool prefetching = false; // the tile loading was asked for by prefetch(), not by a frame
  // Tiles prefetch found absent on the SD: not opened again until a tile is written or the cache is dropped.
  struct Absent {
    int z = -1, x = -1, y = -1;
  } absent[32];
  unsigned absentNext = 0;
  bool isAbsent(int z, int x, int y) const;
  void forgetAbsent(int z, int x, int y);
  void prefetch();
  const Tile* cachedReady(int z, int x, int y);
  struct Failed {
    int z = -1, x = -1, y = -1;
    uint32_t at = 0;
  } failed[16];
  unsigned failedNext = 0;
  // Visible tiles the last frame could not start (one loads at a time), in drawing order.
  struct Want {
    int z, x, y;
  } want[6];
  unsigned wantCount = 0;
  File cacheOut;
  String cacheTarget;
  uint8_t* cacheBuffer = nullptr;
  uint32_t cacheSize = 0, cacheAt = 0, freeAt = 0;
  uint64_t freeBytes = 0;
  double bounds[4] = {};
  bool haveBounds = false;
  bool guessed = false; // the centre is the default (the Netherlands): an area, the IP location or GPS replace it
  void guess();
  void readBounds(JsonVariantConst d);
  bool wasOnline = false, viewChanged = false;
  uint32_t viewChangedAt = 0, locateAt = 0, tileStart = 0, viewStart = 0;
  uint32_t openUs = 0, readUs = 0, cpuUs = 0, crcUs = 0, passes = 0, split[5] = {}; // the last tile: open, read, CRC, unpack ms; loop passes
  void netTick();
  void cacheTick();
  void cacheBegin(int z, int x, int y, const uint16_t* pixels);
  bool recentlyFailed(int z, int x, int y);
  void markView();
  void saveView();
  File input, output;
  String destination;
  int loading = -1;
  uint32_t loadedPixels = 0, readCrc = 0xffffffff, expectedCrc = 0, readSize = 0, fileSize = 0;
  uint32_t writeSize = 0, writeExpected = 0, writeCrc = 0xffffffff, writeExpectedCrc = 0, writeAt = 0;
  uint32_t writePixels = 0;
  uint8_t* uploadBuffer = nullptr;
  uint32_t uploadSize = 0;
  bool compressed = false;
  Tile* request(int z, int x, int y, bool ahead = false);
  void invalidate();
};
extern Maps maps;
uint32_t mapCrc(uint32_t crc, const uint8_t* bytes, size_t size);
