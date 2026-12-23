#include <Arduino.h>

#include "net.h"
#include "panel.h"
#include "screens.h"
#include "webui.h"

// Verschlüsselte Abfragen laufen im Hauptprogramm und brauchen Platz
SET_LOOP_TASK_STACK_SIZE(16 * 1024);

static Panel panel;
static Net net;
static Settings settings;

static constexpr int kTestSteps = 20;
static bool redraw = false;
static int testStep = -1;  // -1: kein Displaytest
static uint32_t testNext = 0;

static void show() {
    panel.full([](Canvas &c) {
        switch (net.state()) {
            case Net::State::Connecting: drawConnecting(c, net.ssid()); break;
            case Net::State::Portal:
                drawSetup(c, net.portalSsid(), net.portalPassword(), net.error());
                break;
            case Net::State::Online: drawStatus(c, settings, net.ip()); break;
        }
    });
}

static void testLoop() {
    if (int32_t(millis() - testNext) < 0) return;
    if (testStep > kTestSteps) {
        testStep = -1;
        redraw = true;
        return;
    }
    const auto moving = [](Canvas &c) { drawTestDynamic(c, testStep, kTestSteps); };
    const uint32_t start = millis();
    if (testStep == 0) panel.full(drawTestStatic, moving);
    else panel.partial(moving);
    Serial.printf("Displaytest %d: %lu ms\n", testStep, (unsigned long)(millis() - start));
    testStep++;
    // Endstand 30 s stehen lassen, damit Zeit für ein Foto bleibt
    testNext = millis() + (testStep > kTestSteps ? 30000 : 2000);
}

void setup() {
    Serial.begin(115200);
    Serial.println("inkplate-abfahrten " FIRMWARE_VERSION);
    settings = loadSettings();
    panel.begin();
    net.begin(settings.host);
    webBegin(net, settings, [] { redraw = true; },
             [] {
                 testStep = 0;
                 testNext = millis();
             });
}

void loop() {
    net.loop();
    webLoop();
    if (net.changed()) redraw = true;
    if (testStep >= 0) {
        testLoop();
    } else if (redraw) {
        redraw = false;
        show();
    }
    delay(2);
}
