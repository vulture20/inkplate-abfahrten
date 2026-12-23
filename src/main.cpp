#include <Arduino.h>

#include "dashboard.h"
#include "auth.h"
#include "fetcher.h"
#include "https.h"
#include "log.h"
#include "net.h"
#include "ota.h"
#include "panel.h"
#include "screens.h"
#include "webui.h"

// Verschlüsselte Abfragen laufen auch im Hauptprogramm und brauchen Platz
SET_LOOP_TASK_STACK_SIZE(16 * 1024);

static Panel panel;
static Net net;
static Settings settings;
static Fetcher fetcher;

static constexpr int kTestSteps = 20;
static constexpr uint32_t kStartTimeout = 30000;
static bool redraw = false;
static int testStep = -1;  // -1: kein Displaytest
static uint32_t testNext = 0;

static bool dashboard = false;  // Abfahrtstafel ist zu sehen
static bool waiting = false;    // warten auf Uhrzeit und erste Daten
static bool showFresh = false;  // nach dem Laden von Hand komplett neu zeichnen
static uint32_t waitUntil = 0, lastFull = 0;
static time_t shownMinute = 0;
static bool shownWeather = false;

static const char *resetReason() {
    switch (esp_reset_reason()) {
        case ESP_RST_POWERON: return "Strom eingeschaltet";
        case ESP_RST_SW: return "Neustart";
        case ESP_RST_PANIC: return "Absturz";
        case ESP_RST_INT_WDT:
        case ESP_RST_TASK_WDT:
        case ESP_RST_WDT: return "Programm hing";
        case ESP_RST_BROWNOUT: return "Spannung zu niedrig";
        default: return "anderer";
    }
}

static bool configured() { return !settings.stops.empty() || settings.weather.valid(); }

static void showMessage() {
    dashboard = false;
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

static void showDashboard(bool full) {
    DashboardView v;
    fetcher.read(v);
    // Wetter gehört zum festen Teil: erste Daten nicht erst nach Minuten zeigen
    if (v.weather.updated && !shownWeather) full = true;
    shownWeather = v.weather.updated;
    v.ip = net.ip();
    v.now = time(nullptr);
    const auto moving = [&](Canvas &c) { drawDashboardMoving(c, v); };
    const uint32_t start = millis();
    if (full) {
        panel.full([&](Canvas &c) { drawDashboardFixed(c, v); }, moving);
        lastFull = millis();
    } else {
        panel.partial(moving);
    }
    // Partielle Updates nicht einzeln protokollieren, sie kämen jede Minute
    if (full) logLine("Kompletter Bildaufbau in %lu ms", (unsigned long)(millis() - start));
    dashboard = true;
    shownMinute = v.now / 60;
}

static void testLoop() {
    if (int32_t(millis() - testNext) < 0) return;
    if (testStep > kTestSteps) {
        testStep = -1;
        redraw = true;
        return;
    }
    const auto moving = [](Canvas &c) { drawTestDynamic(c, testStep, kTestSteps); };
    if (testStep == 0) panel.full(drawTestStatic, moving);
    else panel.partial(moving);
    testStep++;
    // Endstand 30 s stehen lassen, damit Zeit für ein Foto bleibt
    testNext = millis() + (testStep > kTestSteps ? 30000 : 2000);
}

static void displayLoop() {
    if (testStep >= 0) return testLoop();
    const bool clockSet = time(nullptr) > 1700000000;
    if (redraw) {
        redraw = false;
        waiting = false;
        if (net.state() != Net::State::Online || !configured()) return showMessage();
        waiting = true;
        waitUntil = millis() + kStartTimeout;
    }
    if (waiting) {
        const bool late = int32_t(millis() - waitUntil) >= 0;
        if (clockSet && (fetcher.ready() || late)) {
            waiting = false;
            showDashboard(true);
        } else if (late && !clockSet) {
            // Ohne Internet wenigstens die Adresse zeigen und weiter warten
            waitUntil = millis() + 600000;
            showMessage();
        }
        return;
    }
    if (showFresh && fetcher.ready()) {
        showFresh = false;
        if (dashboard) return showDashboard(true);
    }
    if (dashboard && time(nullptr) / 60 != shownMinute)
        showDashboard(millis() - lastFull >= settings.fullMinutes * 60000UL);
}

void setup() {
    Serial.begin(115200);
    logBegin();
    logLine("Start: Version " FIRMWARE_VERSION " (" FIRMWARE_VARIANT "), Grund: %s", resetReason());
    httpsBegin();
    authBegin();
    settings = loadSettings();
    panel.begin();
    net.begin(settings.host);
    fetcher.begin(settings);
    WebActions actions;
    actions.settingsChanged = [] {
        fetcher.configure(settings);
        redraw = true;
    };
    actions.displayTest = [] {
        testStep = 0;
        testNext = millis();
    };
    actions.refreshData = [] {
        logLine("Daten von Hand angefordert");
        fetcher.refresh();
        showFresh = true;
    };
    actions.redraw = [] {
        logLine("Bildaufbau von Hand angefordert");
        if (dashboard) showDashboard(true);
        else redraw = true;
    };
    actions.pause = [](bool pause) {
        fetcher.setOnline(!pause && net.state() == Net::State::Online);
    };
    actions.view = [] {
        DashboardView v;
        fetcher.read(v);
        return v;
    };
    webBegin(net, settings, actions);
}

void loop() {
    net.loop();
    webLoop();
    if (net.changed()) {
        fetcher.setOnline(net.state() == Net::State::Online);
        redraw = true;
    }
    displayLoop();
    // Erreichbar und eine Weile stabil: ein Update gilt als geglückt
    if (millis() > 30000 && net.state() != Net::State::Connecting) otaConfirm();
    delay(2);
}
