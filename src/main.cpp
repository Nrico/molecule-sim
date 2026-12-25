// LOLIN S3 Mini Pro — Brownian / lattice / field biology simulations, wordless.
// Core 0: the active scene's autopilot + physics, one frame every 30 ms.
// Core 1: Arduino loop — input, drawing, DMA push to the panel, LED, serial.
#include <Arduino.h>
#include "board_config.h"
#include "sim.h"
#include "scene.h"
#include "gfx.h"
#include "display.h"
#include "input.h"

#ifndef CPU_MHZ
#define CPU_MHZ 80
#endif

uint32_t simRandom() { return esp_random(); }
uint32_t simMillis() { return millis(); }

static TaskHandle_t renderTask = nullptr;
static SemaphoreHandle_t viewLock;
static uint8_t sharedView[sizeof(ViewHeader) + VIEW_MAX] __attribute__((aligned(4)));
static uint8_t localView[sizeof(ViewHeader) + VIEW_MAX] __attribute__((aligned(4)));
static volatile float physUs = 0;          // smoothed physics time per frame
static String serialLine;

// ---- core 0 -----------------------------------------------------------------------------------
// Heavy scenes ask for a faster clock while they are on screen; everything else stays cool at CPU_MHZ.
static void applyClock(int sc) {
  uint32_t m = SCENES[sc]->mhz ? SCENES[sc]->mhz : CPU_MHZ;
  if (getCpuFrequencyMhz() != m) setCpuFrequencyMhz(m);
}

static void physicsTask(void*) {
  TickType_t last = xTaskGetTickCount();
  uint32_t frame = 0;
  float sceneTime = 0.f;
  int sc = 0;
  SCENES[sc]->reset();
  for (;;) {
    int req = ctl.sceneReq;
    if (req != -1) {
      ctl.sceneReq = -1;
      sc = req == -2 ? (sc + 1) % NSCENES : ((req % NSCENES) + NSCENES) % NSCENES;
      SCENES[sc]->reset(); sceneTime = 0.f;
      applyClock(sc);
    }
    if (ctl.resetReq) { ctl.resetReq = false; SCENES[sc]->reset(); sceneTime = 0.f; }
    if (!ctl.paused) {
      uint32_t t0 = micros();
      SCENES[sc]->step(0.030f);
      physUs = physUs * 0.9f + (micros() - t0) * 0.1f;
      frame++; sceneTime += 0.030f;
      if (ctl.autopilot && sceneTime >= SCENES[sc]->tourSeconds && ctl.sceneReq == -1) ctl.sceneReq = -2;   // tour on
    }
    xSemaphoreTake(viewLock, portMAX_DELAY);
    ViewHeader* h = (ViewHeader*)sharedView;
    h->frame = frame; h->scene = sc; h->autopilot = ctl.autopilot; h->paused = ctl.paused; h->sceneTime = sceneTime;
    SCENES[sc]->publish(sharedView + sizeof(ViewHeader));
    xSemaphoreGive(viewLock);
    xTaskNotifyGive(renderTask);
    if (xTaskDelayUntil(&last, pdMS_TO_TICKS(30)) == pdFALSE) { vTaskDelay(1); last = xTaskGetTickCount(); }   // over budget: still let idle run
  }
}

// ---- serial -----------------------------------------------------------------------------------
static void dumpFb() {
  Serial.println("FB_BEGIN");
  char hex[128 * 4 + 1];
  for (int y = 0; y < 128; y++) {
    for (int x = 0; x < 128; x++) sprintf(hex + x * 4, "%04x", fb[y * 128 + x]);
    Serial.println(hex);
  }
  Serial.println("FB_END");
}

static void serialCmd(const String& l) {
  if (l == "dump") dumpFb();
  else if (l == "auto") ctl.autopilot = !ctl.autopilot;
  else if (l == "reset") ctl.resetReq = true;
  else if (l == "pause") ctl.paused = !ctl.paused;
  else if (l == "zoom") ctl.zoomReq = true;
  else if (l == "next") ctl.sceneReq = -2;
  else if (l.startsWith("scene ")) ctl.sceneReq = l.substring(6).toInt();
  else if (l == "shake") ctl.heat = fminf(5.f, ctl.heat + 3.f);
  else if (l.startsWith("phase ")) ctl.forcePhase = l.substring(6).toInt();
  else if (l == "info") Serial.printf("imu %02x tilt %+.3f g heat %.2f heap %u cpu %lu MHz temp %.1f C\n", inputImuAddr(), ctl.tiltX, ctl.heat, ESP.getFreeHeap(), (unsigned long)getCpuFrequencyMhz(), temperatureRead());
}

static void pollSerial() {
  while (Serial.available()) {
    char c = Serial.read();
    if (c == '\n' || c == '\r') { serialLine.trim(); if (serialLine.length()) serialCmd(serialLine); serialLine = ""; }
    else if (serialLine.length() < 64) serialLine += c;
  }
}

static void displayInit() {
  fb = (uint16_t*)heap_caps_malloc(32768, MALLOC_CAP_INTERNAL);
  for (int i = 0; i < 2; i++) dmaBuf[i] = (uint8_t*)heap_caps_malloc(32768, MALLOC_CAP_DMA);
  if (!fb || !dmaBuf[0] || !dmaBuf[1]) { Serial.println("alloc failed"); while (true) delay(1000); }
  pinMode(LED_POWER, OUTPUT); digitalWrite(LED_POWER, HIGH);
  rgbLedWrite(LED_DATA, 0, 0, 0);
  bool known = screen::readId() == screen::KNOWN_ID;
  lcdInit();
  screen::begin(known, fb, lcdStartPlain, [](uint8_t c, const uint8_t* d, size_t n) { lcdCmd(c, d, n); }, presentNow);
}

#ifdef TEST_PATTERN
void setup() {
  setCpuFrequencyMhz(CPU_MHZ);
  Serial.begin(115200);
  displayInit();
  gfxTestPattern();
  present();
  Serial.println("test pattern: red TL, green TR, blue BL, white BR, magenta border, yellow arrow up");
}
void loop() { pollSerial(); delay(20); }
#else

void setup() {
  setCpuFrequencyMhz(CPU_MHZ);                         // the sims need far less than 240 MHz; runs cooler
  Serial.begin(115200);
  renderTask = xTaskGetCurrentTaskHandle();
  viewLock = xSemaphoreCreateMutex();
  inputInit();
  displayInit();
  if (digitalRead(BTN_MIDDLE) == LOW) {                // hold IO47 at boot: 3 s display test pattern
    gfxTestPattern(); present(); delay(3000);
  }
  simInit();
  xTaskCreatePinnedToCore(physicsTask, "physics", 8192, nullptr, 3, nullptr, 0);
  Serial.printf("biosim ready: %d scenes, imu %02x\n", NSCENES, inputImuAddr());
}

static uint32_t lastMs = 0, logAt = 0, fpsFrames = 0, lastFrame = 0xFFFFFFFF;
static int shownScene = -1, fadeF = 99, dotsF = 99;
static uint32_t ledLast = 0xFFFFFFFF;

void loop() {
  ulTaskNotifyTake(pdTRUE, pdMS_TO_TICKS(60));         // wait for the next physics frame
  uint32_t now = millis();
  float dt = lastMs ? (now - lastMs) / 1000.f : 0.03f;
  lastMs = now;
  inputPoll(clampf(dt, 0.f, 0.2f));
  pollSerial();

  xSemaphoreTake(viewLock, portMAX_DELAY);
  int sc = ((const ViewHeader*)sharedView)->scene;
  memcpy(localView, sharedView, sizeof(ViewHeader) + SCENES[sc]->viewSize);
  xSemaphoreGive(viewLock);
  const ViewHeader& h = *(const ViewHeader*)localView;
  const void* view = localView + sizeof(ViewHeader);

  if (sc != shownScene) {                              // new scene: fresh visuals, fade in, scene dots
    shownScene = sc;
    evTail = evHead;
    camReset(); sparksClear();
    SCENES[sc]->enter();
    fadeF = 0; dotsF = 0; lastFrame = 0xFFFFFFFF;
  }
  bool advanced = h.frame != lastFrame;
  lastFrame = h.frame;
  gfxClip(SIM_H);
  SCENES[sc]->draw(h, view, advanced);
  if (fadeF < 12) { gfxDarken(fadeF / 12.f); fadeF++; }
  if (dotsF < 75) { gfxSceneDots(sc, NSCENES, dotsF < 50 ? 1.f : (75 - dotsF) / 25.f); dotsF++; }
  present();

  C3 c = ledResolve(h.paused);
  uint8_t r = (uint8_t)clampf(c.r * LED_LEVEL, 0, 255), g = (uint8_t)clampf(c.g * LED_LEVEL, 0, 255), b = (uint8_t)clampf(c.b * LED_LEVEL, 0, 255);
  uint32_t v = (r << 16) | (g << 8) | b;
  if (v != ledLast) { ledLast = v; rgbLedWrite(LED_DATA, r, g, b); }

  fpsFrames++;
  if (now - logAt >= 1000) {
    float fps = fpsFrames * 1000.f / (now - logAt);
    logAt = now; fpsFrames = 0;
    char body[220];
    SCENES[sc]->debug(view, body, sizeof(body));
    Serial.printf("[%s%s%s] %s fps=%.0f phys=%.1fms temp=%.0fC\n", SCENES[sc]->name,
                  h.autopilot ? "" : " manual", h.paused ? " paused" : "", body, fps, physUs / 1000.f, temperatureRead());
  }
}
#endif
