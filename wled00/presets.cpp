#include "wled.h"

/*
 * Methods to handle saving and loading presets to/from the filesystem
 */

#ifdef ARDUINO_ARCH_ESP32
static char *tmpRAMbuffer = nullptr;
#endif

static volatile byte presetToApply = 0;
static volatile byte callModeToApply = 0;
static volatile byte presetToSave = 0;
static volatile int8_t saveLedmap = -1;
static char quickLoad[9];
static char saveName[33];
static bool includeBri = true, segBounds = true, selectedOnly = false, playlistSave = false;

static const char *getFileName(bool persist = true) {
  return persist ? "/presets.json" : "/tmp.json";
}

bool presetsSavePending(void) {  // WLEDMM true if presetToSave, playlistSave or saveLedmap
  if (presetToSave > 0) return(true);
  if (playlistSave == true) return(true);
  if (saveLedmap >= 0) return(true);
  return(false);
}
bool presetsActionPending(void) {  // WLEDMM true if presetToApply, presetToSave, playlistSave or saveLedmap
  if (presetToApply > 0) return(true);
  if (presetToSave > 0) return(true);
  if (playlistSave == true) return(true);
  if (saveLedmap >= 0) return(true);
  return(false);
}

#ifdef USERMOD_NEBULITE
// Using ESP32's built-in JPEG encoder instead of camera library
#ifdef ARDUINO_ARCH_ESP32
#include "esp_camera.h"  // For pixformat_t enum only
#endif

unsigned long nebulitePresetRecordingLastRecord = 0;
// Small buffer to hold just the filename (not the entire base64 encoded data!)
char nebuliteJsonBuffer[64]; // Only needs to hold filename like "/rec-1.jpg?v=12345"

// Global recording buffer for raw LED data (RGB888)
static uint8_t* nebuliteFrameBuffer = nullptr;
uint32_t pos = 0;

// Lightweight JPEG encoder using ESP32's built-in encoder (no camera library needed)
// Simple JPEG encoder callback for writing to file
static size_t file_writer(void* arg, size_t index, const void* data, size_t len) {
    File* f = (File*) arg;
    if (len == 0) return 0;  // encoding finished
    size_t written = f->write((const uint8_t*)data, len);
    return written;
}

// New version: generator uses the pre-recorded LED frame data.
static bool generateJPEGFromNebuliteBuffer(uint16_t ledCount, uint16_t numFrames, const char* outFile, uint8_t* imageBuffer) {
    // Open file for writing JPEG data.
    File f = WLED_FS.open(outFile, FILE_WRITE);
    if (!f) {
        Serial.print(F("Failed to open file for writing: "));
        Serial.println(outFile);
        return false;
    }

    // Build a camera framebuffer structure for the JPEG encoder
    camera_fb_t fb;
    fb.width  = ledCount;
    fb.height = numFrames;
    fb.buf    = imageBuffer;
    fb.len    = ledCount * numFrames * 3; // RGB888 format
    fb.format = PIXFORMAT_RGB888;

    uint8_t quality = 90;

    // Use ESP32's built-in frame2jpg_cb function
    bool ok = frame2jpg_cb(&fb, quality, file_writer, (void*)&f);
    f.close();

    if (!ok) {
        Serial.print(F("Could not encode JPEG to "));
        Serial.println(outFile);
        return false;
    }

    f = WLED_FS.open(outFile, FILE_READ);
    if (f) {
        uint32_t dataSize = f.size();
        f.close();
        Serial.print(F("Wrote JPEG to "));
        Serial.print(outFile);
        Serial.print(F(" (size: "));
        Serial.print(dataSize);
        Serial.println(F(" bytes)."));
    }
    return true;
}

static bool handleRecording() {
  if (presetToSave == 0 || presetToSave == 250) return true;

  if (pos == 0) {
      Serial.println("NEBULITE started recording at pos 0");
      // Allocate the global recording buffer.
      uint16_t totalFrames = NEBULITE_PRESET_RECORD_FRAMERATE * NEBULITE_PRESET_RECORD_DURATION;
      uint32_t totalBytes = strip.getLengthTotal() * 3UL * totalFrames;
      nebuliteFrameBuffer = new uint8_t[totalBytes];
      if (!nebuliteFrameBuffer) {
          Serial.println(F("Failed to allocate frame buffer"));
          return true; // abort recording
      }
  }

  if (nebulitePresetRecordingLastRecord < millis() - (1000 / NEBULITE_PRESET_RECORD_FRAMERATE)) {
    uint32_t recordTotalBytes = strip.getLengthTotal() * 3 * NEBULITE_PRESET_RECORD_FRAMERATE * NEBULITE_PRESET_RECORD_DURATION;

    // Capture one frame of LED data into nebuliteFrameBuffer.
    for (uint16_t i = 0; i < strip.getLengthTotal(); i++) {
      uint32_t c = strip.getPixelColor(i); // Use getPixelColor for full brightness (not getPixelColorRestored)
      // Assuming your LED color components are extracted as follows:
      uint8_t r = R(c);
      uint8_t g = G(c);
      uint8_t b = B(c);
      uint8_t w = W(c);

      // Choose mixing coefficients based on your warm white's characteristics.
      // Here, warm white boosts red the most, a bit less for green, and even less for blue.
      const float kR = 0.7;  // Adjust as needed
      const float kG = 0.5;  // Adjust as needed
      const float kB = 0.3;  // Adjust as needed

      // Blend white into each channel (using qadd8 to saturate at 255)
      uint8_t mixedR = qadd8(r, (uint8_t)(w * kR));
      uint8_t mixedG = qadd8(g, (uint8_t)(w * kG));
      uint8_t mixedB = qadd8(b, (uint8_t)(w * kB));

      // Write the values in the proper order for PIXFORMAT_RGB888: R, then G, then B.
      nebuliteFrameBuffer[pos++] = mixedB;
      nebuliteFrameBuffer[pos++] = mixedG;
      nebuliteFrameBuffer[pos++] = mixedR;
    }
    Serial.print("Recording… pos = ");
    Serial.println(pos);

    if (pos >= recordTotalBytes) {
      Serial.print("NEBULITE finished recording at pos ");
      Serial.println(pos);

      uint16_t frames = NEBULITE_PRESET_RECORD_FRAMERATE * NEBULITE_PRESET_RECORD_DURATION;
      char filename[32];
      sprintf(filename, "/rec-%d.jpg", presetToSave);
      bool ok = generateJPEGFromNebuliteBuffer(
        strip.getLengthTotal(),
        frames,
        filename,
        nebuliteFrameBuffer
      );

      if (ok) {
        // Append a cache key (e.g. using millis())
        char filenameWithHash[64];
        sprintf(filenameWithHash, "%s?v=%lu", filename, millis());
        strlcpy(nebuliteJsonBuffer, filenameWithHash, sizeof(nebuliteJsonBuffer));
      } else {
          strlcpy(nebuliteJsonBuffer, "JPEGFailed", sizeof(nebuliteJsonBuffer));
      }

      nebulitePresetRecordingLastRecord = 0;
      pos = 0;
      delete[] nebuliteFrameBuffer;
      nebuliteFrameBuffer = nullptr;
      return true;
    }
    nebulitePresetRecordingLastRecord = millis();
  }
  return false;
}
#endif

static void doSaveState() {
  bool persist = (presetToSave < 251);
  const char *filename = getFileName(persist);

  if (!requestJSONBufferLock(10)) return; // will set fileDoc

  initPresetsFile(); // just in case if someone deleted presets.json using /edit
  JsonObject sObj = doc.to<JsonObject>();

  DEBUG_PRINTLN(F("Serialize current state"));
  if (playlistSave) {
    serializePlaylist(sObj);
    if (includeBri) sObj["on"] = true;
  } else {
    serializeState(sObj, true, includeBri, segBounds, selectedOnly);
  }
  sObj["n"] = saveName;

  #ifdef USERMOD_NEBULITE
    sObj["r"] = (String) nebuliteJsonBuffer;
  #endif

  if (quickLoad[0]) sObj[F("ql")] = quickLoad;
  if (saveLedmap >= 0) sObj[F("ledmap")] = saveLedmap;

  #ifdef WLED_DEBUG
    DEBUG_PRINTLN(F("Serialized preset"));
    serializeJson(doc,Serial);
    DEBUG_PRINTLN();
  #endif

  #if defined(ARDUINO_ARCH_ESP32)
  if (!persist) {
    if (tmpRAMbuffer!=nullptr) free(tmpRAMbuffer);
    size_t len = measureJson(*fileDoc) + 1;
    DEBUG_PRINTLN(len);
    // if possible use SPI RAM on ESP32
    #if defined(BOARD_HAS_PSRAM) && (defined(WLED_USE_PSRAM) || defined(WLED_USE_PSRAM_JSON))        // WLEDMM
    if (psramFound())
      tmpRAMbuffer = (char*) ps_malloc(len);
    else
    #endif
      tmpRAMbuffer = (char*) malloc(len);
    if (tmpRAMbuffer!=nullptr) {
      serializeJson(*fileDoc, tmpRAMbuffer, len);
    } else {
      writeObjectToFileUsingId(filename, presetToSave, fileDoc);
    }
  } else
  #endif
  writeObjectToFileUsingId(filename, presetToSave, fileDoc);

  if (persist) presetsModifiedTime = toki.second(); //unix time
  releaseJSONBufferLock();
  updateFSInfo();

  // clean up
  saveLedmap   = -1;
  presetToSave = 0;
  saveName[0]  = '\0';
  quickLoad[0] = '\0';
  playlistSave = false;
}

bool getPresetName(byte index, String& name)
{
  if (!requestJSONBufferLock(19)) return false;
  bool presetExists = false;
  if (readObjectFromFileUsingId(getFileName(), index, &doc))
  {
    JsonObject fdo = doc.as<JsonObject>();
    if (fdo["n"]) {
      name = (const char*)(fdo["n"]);
      presetExists = true;
    }
  }
  releaseJSONBufferLock();
  return presetExists;
}

void initPresetsFile()
{
  if (WLED_FS.exists(getFileName())) return;

  StaticJsonDocument<64> doc;
  JsonObject sObj = doc.to<JsonObject>();
  sObj.createNestedObject("0");
  File f = WLED_FS.open(getFileName(), "w");
  if (!f) {
    errorFlag = ERR_FS_GENERAL;
    return;
  }
  serializeJson(doc, f);
  f.close();
}

bool applyPreset(byte index, byte callMode)
{
  DEBUG_PRINT(F("Request to apply preset: "));
  DEBUG_PRINTLN(index);
  presetToApply = index;
  callModeToApply = callMode;
  return true;
}

// apply preset or fallback to a effect and palette if it doesn't exist
void applyPresetWithFallback(uint8_t index, uint8_t callMode, uint8_t effectID, uint8_t paletteID)
{
  applyPreset(index, callMode);
  //these two will be overwritten if preset exists in handlePresets()
  effectCurrent = effectID;
  effectPalette = paletteID;
}

void handlePresets()
{
  if (presetToSave) {
    #ifdef USERMOD_NEBULITE
    if (handleRecording())
    #endif
    doSaveState();
    return;
  }

  if (presetToApply == 0 || fileDoc) return; // no preset waiting to apply, or JSON buffer is already allocated, return to loop until free

  bool changePreset = false;
  uint8_t tmpPreset = presetToApply; // store temporary since deserializeState() may call applyPreset()
  uint8_t tmpMode   = callModeToApply;

  JsonObject fdo;
  const char *filename = getFileName(tmpPreset < 255);

  // allocate buffer
  if (!requestJSONBufferLock(9)) return;  // will also assign fileDoc

  presetToApply = 0; //clear request for preset
  callModeToApply = 0;
  byte presetErrorFlag = ERR_NONE;

  DEBUG_PRINT(F("Applying preset: "));
  DEBUG_PRINTLN(tmpPreset);

  bool haveLocked = false;
  #if defined(ARDUINO_ARCH_ESP32)   // WLEDMM we apply this workaround to all esp32 boards (S3 and classic esp32 included)
  //#if defined(ARDUINO_ARCH_ESP32S2) || defined(ARDUINO_ARCH_ESP32C3)
  // in case we are called from web UI, wait until strip.service() is done
  if (!suspendStripService) { suspendStripService = true; haveLocked = true; } // only lock service if not locked already
  unsigned long waitstart = millis();
  while (strip.isServicing() && millis() - waitstart < FRAMETIME_FIXED) delay(1); // wait for effects to finish updating

  strip.fill(BLACK); strip.show(); // experimental: set LEDs to black while new preset loads (instead of freezing effects)

  unsigned long start = millis();
  while (strip.isUpdating() && millis() - start < FRAMETIME_FIXED) delay(1); // wait for strip to finish updating, accessing FS during sendout causes glitches // WLEDMM delay instead of yield
  #endif

  #ifdef ARDUINO_ARCH_ESP32
  if (tmpPreset==255 && tmpRAMbuffer!=nullptr) {
    deserializeJson(*fileDoc,tmpRAMbuffer);
    if ((errorFlag == ERR_FS_PLOAD) || (errorFlag == ERR_JSON)) errorFlag = ERR_NONE;  // WLEDMM only reset our own error
  } else
  #endif
  {
    presetErrorFlag = readObjectFromFileUsingId(filename, tmpPreset, fileDoc) ? ERR_NONE : ERR_FS_PLOAD;
    if ((errorFlag == ERR_FS_PLOAD) || (errorFlag == ERR_JSON)) errorFlag = ERR_NONE;  // WLEDMM only reset our own error
    if (presetErrorFlag == ERR_FS_PLOAD) errorFlag = presetErrorFlag;
  }
  if (haveLocked) suspendStripService = false; // WLEDMM unlock effects after presets file was loaded
  fdo = fileDoc->as<JsonObject>();

  //HTTP API commands
  const char* httpwin = fdo["win"];
  if (httpwin) {
    String apireq = "win"; // reduce flash string usage
    apireq += F("&IN&"); // internal call
    apireq += httpwin;
    handleSet(nullptr, apireq, false); // may call applyPreset() via PL=
    setValuesFromFirstSelectedSeg(); // fills legacy values
    changePreset = true;
  } else {
    if (!fdo["seg"].isNull() || !fdo["on"].isNull() || !fdo["bri"].isNull() || !fdo["nl"].isNull() || !fdo["ps"].isNull() || !fdo[F("playlist")].isNull()) changePreset = true;
    if (!(tmpMode == CALL_MODE_BUTTON_PRESET && fdo["ps"].is<const char *>() && strchr(fdo["ps"].as<const char *>(),'~') != strrchr(fdo["ps"].as<const char *>(),'~')))
      fdo.remove("ps"); // remove load request for presets to prevent recursive crash (if not called by button and contains preset cycling string "1~5~")
    deserializeState(fdo, CALL_MODE_NO_NOTIFY, tmpPreset); // may change presetToApply by calling applyPreset()
  }
  if (!presetErrorFlag && tmpPreset < 255 && changePreset) currentPreset = tmpPreset;

  #if defined(ARDUINO_ARCH_ESP32)
  //Aircoookie recommended not to delete buffer
  if (tmpPreset==255 && tmpRAMbuffer!=nullptr) {
    free(tmpRAMbuffer);
    tmpRAMbuffer = nullptr;
  }
  #endif

  releaseJSONBufferLock(); // will also clear fileDoc
  if (changePreset) notify(tmpMode); // force UDP notification
  stateUpdated(tmpMode);  // was colorUpdated() if anything breaks
  updateInterfaces(tmpMode);
}

//called from handleSet(PS=) [network callback (fileDoc==nullptr), IR (irrational), deserializeState, UDP] and deserializeState() [network callback (filedoc!=nullptr)]
void savePreset(byte index, const char* pname, JsonObject sObj)
{
  if (index == 0 || (index > 250 && index < 255)) return;
  if (pname) strlcpy(saveName, pname, 33);
  else {
    if (sObj["n"].is<const char*>()) strlcpy(saveName, sObj["n"].as<const char*>(), 33);
    else                             sprintf_P(saveName, PSTR("Preset %d"), index);
  }

  DEBUG_PRINT(F("Saving preset (")); DEBUG_PRINT(index); DEBUG_PRINT(F(") ")); DEBUG_PRINTLN(saveName);

  presetToSave = index;
  playlistSave = false;
  if (sObj[F("ql")].is<const char*>()) strlcpy(quickLoad, sObj[F("ql")].as<const char*>(), 9); // client limits QL to 2 chars, buffer for 8 bytes to allow unicode

  if (sObj.size()==0 || sObj["o"].isNull()) { // no "o" means not a playlist or custom API call, saving of state is async (not immediately)
    includeBri   = sObj["ib"].as<bool>() || sObj.size()==0 || index==255; // temporary preset needs brightness
    segBounds    = sObj["sb"].as<bool>() || sObj.size()==0 || index==255; // temporary preset needs bounds
    selectedOnly = sObj[F("sc")].as<bool>();
    saveLedmap   = sObj[F("ledmap")] | -1;
  } else {
    // this is a playlist or API call
    if (sObj[F("playlist")].isNull()) {
      // we will save API call immediately (often causes presets.json corruption)
      presetToSave = 0;
      if (index > 250 || !fileDoc) return; // cannot save API calls to temporary preset (255)
      sObj.remove("o");
      sObj.remove("v");
      sObj.remove("time");
      sObj.remove(F("error"));
      sObj.remove(F("psave"));
      if (sObj["n"].isNull()) sObj["n"] = saveName;
      initPresetsFile(); // just in case if someone deleted presets.json using /edit
      writeObjectToFileUsingId(getFileName(index<255), index, fileDoc);
      presetsModifiedTime = toki.second(); //unix time
      updateFSInfo();
    } else {
      // store playlist
      // WARNING: playlist will be loaded in json.cpp after this call and will have repeat counter increased by 1
      includeBri   = true; // !sObj["on"].isNull();
      playlistSave = true;
    }
  }
}

void deletePreset(byte index) {
  StaticJsonDocument<24> empty;
  writeObjectToFileUsingId(getFileName(), index, &empty);
  presetsModifiedTime = toki.second(); //unix time
  updateFSInfo();
}


static uint8_t presetIndex = 1;
void iteratePreset() {
  String name = "";
  if (!getPresetName(++presetIndex, name)) {
    presetIndex = 1;
  }
  Serial.println("Applying preset: " + name);
  applyPreset(presetIndex, CALL_MODE_BUTTON_PRESET);
  stateChanged = true;
  colorUpdated(CALL_MODE_BUTTON);
}
void iteratePresetReverse() {
  String name = "";
  if (!getPresetName(--presetIndex, name)) {
    presetIndex = 1;
  }
  Serial.println("Applying preset: " + name);
  applyPreset(presetIndex, CALL_MODE_BUTTON_PRESET);
  stateChanged = true;
  colorUpdated(CALL_MODE_BUTTON);
}