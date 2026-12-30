#include "core/Version.h"
#include <Arduino.h>
#include "core/App.h"
#include "core/Config.h"
#include "hw/Hardware.h"
#include "mesh/MeshRadio.h"
#include "net/BleDiagnostics.h"
#include "apps/Maps.h"
#include "ui/Navigation.h"
#include "apps/Radar.h"
#include "net/WifiDiagnostics.h"
#include "net/Internet.h"
#include "net/Updater.h"
#include "games/chess/ChessNet.h"
#include "games/duel/Duel.h"
#include "games/chess/ChessTour.h"
#include "games/chess/ChessSync.h"
#include "games/pet/Pet.h"
#include "games/dice/Dice.h"
#include "hw/Board.h"
#include "core/Power.h"
#include "mesh/Companion.h"
#include "mesh/QuickSend.h"
#include "ui/Notifications.h"
#include "apps/People.h"
#include "apps/Wardrive.h"
#include "apps/BatteryLog.h"
#include "apps/Spectrum.h"
#include "mesh/Airtime.h"
#include <Wire.h>
#include <esp_log.h>
#include <esp_system.h>
#include <memory>
#include <new>
#include <utility>
#if defined(MM_NATIVE_USB)
#include <hal/usb_serial_jtag_ll.h>
#endif
namespace {
uint8_t* usbBytes = nullptr;
std::unique_ptr<String> usbText;
bool usbBusy() { return usbBytes || usbText; }
size_t usbSize = 0, usbOffset = 0;
#if !defined(MM_NATIVE_USB)
unsigned usbBaud = 115200, pendingBaud = 0;
#endif
uint32_t baudExpires = 0;
// MeshCore companion apps over USB: '<', a 16-bit length and the frame in; '>', the length and the frame out.
// A text command on the port ends that link, so the frames never mix with text replies.
uint8_t appFrame[companion::MaxFrame];
int appState = -1;
size_t appLength = 0, appGot = 0; // -1: text; 0, 1: length; 2: frame
void usbFrame(const uint8_t* frame, size_t length) {
  usbSize = length + 3;
  usbOffset = 0;
  usbBytes = (uint8_t*)malloc(usbSize);
  if(!usbBytes) {
    usbSize = 0;
    return;
  }
  usbBytes[0] = '>';
  usbBytes[1] = length & 255;
  usbBytes[2] = length >> 8;
  memcpy(usbBytes + 3, frame, length);
}
void usbLine(String value) {
  // Own the command's existing string instead of allocating a second full JSON reply.
  usbText.reset(new(std::nothrow) String(std::move(value)));
  usbOffset = 0;
  if(!usbText) {
    usbSize = 0;
    Serial.println("ERR USB output allocation");
    return;
  }
  usbSize = usbText->length() + 1; // newline is sent separately, without growing the buffer
}
void usbScreenshot() {
  unsigned width = hardware.canvas->width(), height = hardware.canvas->height(), size = width * height * 2;
  char header[64];
  unsigned length = snprintf(header, sizeof(header), "RGB565 %u %u %u\n", width, height, size);
  usbSize = length + size + 1;
  usbOffset = 0;
  usbBytes = (uint8_t*)malloc(usbSize);
  if(!usbBytes) {
    usbSize = 0;
    Serial.println("ERR screenshot allocation");
    return;
  }
  memcpy(usbBytes, header, length);
  memcpy(usbBytes + length, hardware.canvas->getBuffer(), size);
  usbBytes[usbSize - 1] = '\n';
}
void usbTick() {
#if defined(MM_NATIVE_USB)
  // The Arduino HWCDC driver can leave bytes queued when its SOF connection
  // check briefly reports disconnection. Kick the FIFO without clearing it.
  if(HWCDC::isPlugged() && Serial.availableForWrite() < 2048) {
    usb_serial_jtag_ll_txfifo_flush();
    usb_serial_jtag_ll_ena_intr_mask(USB_SERIAL_JTAG_INTR_SERIAL_IN_EMPTY);
  }
#endif
  if(!usbBusy()) return;
  int available = Serial.availableForWrite();
  if(available <= 0) return;
  size_t count = usbSize >= usbOffset ? min(size_t(available), min(size_t(256), usbSize - usbOffset)) : 0;
  if(usbText) {
    if(usbOffset < usbText->length()) usbOffset += Serial.write((const uint8_t*)usbText->c_str() + usbOffset, min(count, size_t(usbText->length() - usbOffset)));
    else usbOffset += Serial.write(uint8_t('\n'));
    if(usbOffset == usbSize) {
      usbText.reset();
      usbSize = usbOffset = 0;
    }
    return;
  }
  usbOffset += Serial.write(usbBytes + usbOffset, count);
  if(usbOffset == usbSize) {
    free(usbBytes);
    usbBytes = nullptr;
    usbSize = usbOffset = 0;
  }
}
}
#if defined(MM_BOOT_TRACE)
// Diagnostic builds only (-D MM_BOOT_TRACE): print each start step.
#define BOOT(step)                                  \
  do {                                              \
    Serial.printf("BOOT %lu " step "\n", millis()); \
    Serial.flush();                                 \
    delay(30);                                      \
  } while(0)
#else
#define BOOT(step) \
  do {             \
  } while(0)
#endif
void appSetup() {
  powerBootCheck(); // woken from power off by a short press: back to sleep
  Serial.setRxBufferSize(2048);
  Serial.setTxBufferSize(2048);
  Serial.begin(115200);
  powerWake(); // the in-use clock before Wi-Fi or Bluetooth can start: they keep the clock they start with
  delay(300);
  Serial.printf("\n" MESHMM_FIRMWARE " / " MM_BOARD_NAME " / reset=%d\n", esp_reset_reason());
  BOOT("config");
  config.load();
  BOOT("clock");
  hardware.beginClock();
  BOOT("hardware");
  hardware.begin();
#if !defined(MM_COMPACT)
  uiSplash();
#endif
  // Boot chime: a rising major arpeggio (G6, C7, E7), bright and short, so the user hears the speaker work while
  // the device starts. tone() queues the notes and plays them in the background; Sound off or quiet hours keep it
  // silent (Hardware::ping), and the Heltec V4 has no buzzer.
  hardware.ping(1568, 90);
  hardware.ping(2093, 90);
  hardware.ping(2637, 180);
  BOOT("chess");
  chessNet.begin();
  duels.begin();
  tour::net.begin();
  BOOT("radio");
  meshRadio.begin();
  BOOT("pet");
  creature.begin();
  BOOT("dice");
  dicer.begin();
  BOOT("maps");
  maps.begin();
  internet.begin(); // a server keeps Wi-Fi for the device page only
  quickSend::begin();
  people::begin();
  wardrive::begin();
  battlog::begin();
  BOOT("navigation");
  navigation.begin();
  BOOT("portal");
  portalBegin();
  BOOT("ui");
  uiBegin();
  // Bluetooth left on comes back after a restart (power, RESET, auto-reset of a USB-UART bridge), unless the restart was a crash.
  {
    esp_reset_reason_t r = esp_reset_reason();
    if(config.bleOn && r != ESP_RST_PANIC && r != ESP_RST_INT_WDT && r != ESP_RST_TASK_WDT && r != ESP_RST_WDT) {
      BOOT("ble");
      bleToggle();
    }
  }
  BOOT("selftest");
  Serial.println(meshRadio.selfTest() ? "SELFTEST crypto/UTF-8/tamper PASS" : "SELFTEST FAIL");
  Serial.println("READY: USB commands are available; type help");
  // From here the port carries replies and companion frames only. ESP-IDF's drivers print from their own tasks (Wi-Fi
  // off: "wifi:timeout when WiFi un-init"), and such a line broke the reply being sent. A panic report does not use this log.
  esp_log_level_set("*", ESP_LOG_NONE);
}
void appLoop() {
  hardware.tick();
  meshRadio.tick();
  if(config.role == RoleNormal) {
    chessNet.tick();
    duels.tick();
    tour::net.tick();
    ledger::exchange.tick();
  } // games wait for the normal mode
  internet.tick();
  maps.tick();
#if !defined(MM_COMPACT)
  updater::tick();
#endif
  navigation.tick();
  radar.tick();
  people::tick();
  wardrive::tick();
  battlog::tick();
  airtime::tick();
#if !defined(MM_COMPACT)
  spectrum::tick();
#endif
  notifications::tick();
  creature.tick();
  dicer.tick();
  int key = hardware.readKey();
  if(key) {
    powerWake();
    uiKeyboardKey(key);
  }
  static String command;
  unsigned budget = 256;
  if(!usbBusy() && Serial.available()) powerWake();
  while(!usbBusy() && Serial.available() && budget--) {
    char c = Serial.read();
    baudExpires = millis() + 10000;
    if(appState >= 0) {
      uint8_t b = c;
      if(appState == 0) {
        appLength = b;
        appState = 1;
      } else if(appState == 1) {
        appLength |= size_t(b) << 8;
        appGot = 0;
        appState = appLength ? 2 : -1;
      } else {
        if(appGot < sizeof(appFrame)) appFrame[appGot] = b;
        if(++appGot >= appLength) {
          appState = -1;
          if(appLength <= sizeof(appFrame)) companion::command(appFrame, appLength, companion::LinkUsb);
        }
      }
      continue;
    }
    if(c == '<' && !command.length()) {
      appState = 0;
      continue;
    }
    if(c == '\n') {
      companion::disconnected(companion::LinkUsb);
      if(command.startsWith("baud ")) {
#if defined(MM_NATIVE_USB)
        usbLine("ERR native USB does not need baud switching");
#else
        unsigned rate = command.substring(5).toInt();
        if(rate == 115200 || rate == 460800 || rate == 921600) {
          pendingBaud = rate;
          usbLine("OK USB baud switching");
        } else usbLine("ERR baud 115200/460800/921600");
#endif
      } else if(command == "screenshot") usbScreenshot();
      else if(command == "uiperf") usbLine(uiPerf());
      // Research: raw CSI lines ("CSI us rssi iqhex") while on; beacon frames per second.
      else if(command == "csistream on" || command == "csistream off") {
        radar.csiStream = command.endsWith("on");
        usbLine(radar.csiStream ? "OK CSI stream on" : "OK CSI stream off");
      } else if(command.startsWith("csirate ")) {
        radar.setBeaconHz(command.substring(8).toInt());
        usbLine("OK beacon " + String(radar.beaconHz) + " Hz");
      } else if(command == "bleprobe") usbLine(bleProbeResult());
      else if(command == "wifiprobe") usbLine(wifiProbeResult());
      else if(command.startsWith("wifiprobe ")) {
        JsonDocument d;
        if(deserializeJson(d, command.substring(10))) usbLine("ERR Wi-Fi probe JSON");
        else usbLine(startWifiProbe(d.as<JsonObjectConst>()));
      } else if(command.startsWith("bleprobe ")) {
        JsonDocument options;
        if(deserializeJson(options, command.substring(9)) || !options.is<JsonObject>()) usbLine("ERR bleprobe JSON");
        else usbLine(startBleProbe(options.as<JsonObjectConst>()));
      }
#if !defined(MM_COMPACT)
      // The sensor bus (Wire) and the keyboard bus (Wire1): which addresses answer, e.g. a keyboard that does not.
      else if(command == "i2cscan") {
        String r = "I2C main";
        for(TwoWire* bus : {&Wire, &Wire1}) {
          if(bus == &Wire1) r += " | keys";
          for(uint8_t a = 1; a < 127; a++) {
            bus->beginTransmission(a);
            if(!bus->endTransmission()) r += " 0x" + String(a, HEX);
          }
        }
        usbLine(r);
      }
#endif
      else if(command.startsWith("uikey ")) {
        uiKey(strtol(command.substring(6).c_str(), nullptr, 0));
        usbLine("OK UI key");
      }
#if !defined(MM_COMPACT)
      // "uitouch t|h X Y" or "uitouch u|d|l|r": touch gestures on the 320x240 UI, for checks without a finger.
      else if(command.startsWith("uitouch ") && command.length() > 8 && strchr("thudlr", command[8])) {
        int x = 0, y = 0;
        sscanf(command.c_str() + 9, "%d %d", &x, &y);
        uiTouch(command[8], x, y);
        usbLine("OK UI touch");
      }
#endif
      else
        usbLine(executeCommand(command));
      command = "";
    } else if(c != '\r' && command.length() < 1024) command += c;
    else if(command.length() >= 1024) {
      command = "";
      usbLine("ERR command too long");
    }
  }
  portalTick();
  uiTick();
  usbTick();
  if(!usbBusy()) {
    uint8_t frame[companion::MaxFrame];
    size_t length = companion::next(frame, companion::LinkUsb);
    if(length) usbFrame(frame, length);
  }
  restartTick();
  powerOffTick();
  if(radar.csiStream && !usbBusy()) {
    String line;
    for(int i = 0; i < 8 && Serial.availableForWrite() >= 240 && radar.streamLine(line); i++) Serial.println(line);
  }
#if !defined(MM_NATIVE_USB)
  if(!usbBusy() && (pendingBaud || (usbBaud != 115200 && int32_t(millis() - baudExpires) >= 0))) {
    Serial.flush();
    usbBaud = pendingBaud ? pendingBaud : 115200;
    pendingBaud = 0;
    Serial.updateBaudRate(usbBaud);
    baudExpires = millis() + 10000;
  }
#endif
#if defined(MM_NATIVE_USB)
  powerTick(!usbBusy());
#else
  powerTick(!usbBusy() && !pendingBaud && usbBaud == 115200);
#endif
}
void setup() { appSetup(); }
void loop() { appLoop(); }
