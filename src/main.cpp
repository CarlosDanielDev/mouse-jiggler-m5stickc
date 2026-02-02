#include <M5Unified.h>
#include <BleMouse.h>
#include <Preferences.h>

// ============================================================================
// Configuration Constants
// ============================================================================

namespace Config {
  // Device
  constexpr const char* DEVICE_NAME = "Jiggler";
  constexpr const char* MANUFACTURER = "M5Stack";
  constexpr uint8_t BATTERY_LEVEL = 100;

  // Preferences
  constexpr const char* PREFS_NAMESPACE = "jiggler";
  constexpr const char* PREFS_KEY_ZOOM = "zoom";
  constexpr const char* PREFS_KEY_INTERVAL = "interval";

  // Display
  constexpr uint8_t DISPLAY_ROTATION = 3;
  constexpr uint8_t DISPLAY_BRIGHTNESS = 255;
  constexpr int STATUS_BAR_HEIGHT = 10;

  // Timing
  constexpr unsigned long LOOP_DELAY_MS = 10;
  constexpr unsigned long BLE_INIT_DELAY_MS = 1000;
  constexpr unsigned long GOODBYE_DELAY_MS = 2000;
  constexpr unsigned long DISPLAY_UPDATE_INTERVAL_MS = 1000;
  constexpr unsigned long JIGGLE_MOVE_DELAY_MS = 50;

  // Mouse movement
  constexpr int8_t JIGGLE_DISTANCE = 1;

  // Power saving
  constexpr uint8_t BRIGHTNESS_ACTIVE = 80;      // Reduced from 255
  constexpr uint8_t BRIGHTNESS_DIM = 20;         // Dimmed when idle
  constexpr uint8_t BRIGHTNESS_OFF = 0;          // Screen off
  constexpr unsigned long DIM_TIMEOUT_MS = 5000; // Dim after 5s inactivity
  constexpr unsigned long OFF_TIMEOUT_MS = 15000; // Screen off after 15s
  constexpr unsigned long SLEEP_LOOP_DELAY_MS = 100; // Slower polling when idle
}

namespace Layout {
  constexpr int TITLE_Y = 15;
  constexpr int MENU_START_Y = 35;
  constexpr int MENU_ITEM_SPACING = 18;
  constexpr int MARGIN_LEFT = 5;
  constexpr int STATUS_BAR_TEXT_Y = 2;
  constexpr int COUNTDOWN_Y = 45;
  constexpr int BLE_STATUS_Y = 75;
}

namespace Colors {
  constexpr uint16_t DOS_GREEN = 0x07E0;
  constexpr uint16_t BACKGROUND = BLACK;
  constexpr uint16_t HIGHLIGHT_BG = YELLOW;
  constexpr uint16_t ERROR = RED;
}

namespace BatteryThresholds {
  constexpr int LEVEL_HIGH = 75;
  constexpr int LEVEL_MEDIUM = 50;
  constexpr int LEVEL_LOW = 25;
}

// ============================================================================
// Data Structures
// ============================================================================

struct IntervalOption {
  unsigned long milliseconds;
  const char* label;
};

constexpr IntervalOption INTERVAL_OPTIONS[] = {
  {5000,   "5s"},
  {10000,  "10s"},
  {30000,  "30s"},
  {60000,  "1m"},
  {120000, "2m"},
  {300000, "5m"}
};
constexpr int INTERVAL_OPTIONS_COUNT = sizeof(INTERVAL_OPTIONS) / sizeof(INTERVAL_OPTIONS[0]);

constexpr const char* ZOOM_LABELS[] = {"Small", "Medium", "Large"};
constexpr int ZOOM_OPTIONS_COUNT = sizeof(ZOOM_LABELS) / sizeof(ZOOM_LABELS[0]);

constexpr const char* MAIN_MENU_ITEMS[] = {"Interval", "Start", "Zoom", "Quit"};
constexpr int MAIN_MENU_ITEMS_COUNT = sizeof(MAIN_MENU_ITEMS) / sizeof(MAIN_MENU_ITEMS[0]);

enum class AppState {
  MainMenu,
  IntervalMenu,
  ZoomMenu,
  Running
};

enum class MainMenuAction {
  SetInterval = 0,
  Start = 1,
  SetZoom = 2,
  Quit = 3
};

// ============================================================================
// Application State
// ============================================================================

struct JigglerState {
  AppState currentScreen = AppState::MainMenu;
  int menuSelection = 0;
  int intervalSelection = 3;
  int textZoom = 1;
  bool isRunning = false;
  unsigned long lastJiggleTime = 0;
  int moveDirection = 1;
  unsigned long lastDisplayUpdate = 0;
  
  // Power management
  unsigned long lastActivityTime = 0;
  uint8_t currentBrightness = Config::BRIGHTNESS_ACTIVE;
  bool displayOn = true;

  unsigned long getInterval() const {
    return INTERVAL_OPTIONS[intervalSelection].milliseconds;
  }

  const char* getIntervalLabel() const {
    return INTERVAL_OPTIONS[intervalSelection].label;
  }

  const char* getZoomLabel() const {
    return ZOOM_LABELS[textZoom];
  }
  
  void recordActivity() {
    lastActivityTime = millis();
  }
};

// ============================================================================
// Global Instances
// ============================================================================

BleMouse bleMouse(Config::DEVICE_NAME, Config::MANUFACTURER, Config::BATTERY_LEVEL);
Preferences preferences;
JigglerState state;

// Forward declarations
void renderMainMenu();
void renderIntervalMenu();
void renderZoomMenu();
void renderRunningScreen();

// ============================================================================
// Power Management
// ============================================================================

void setBrightness(uint8_t brightness) {
  if (state.currentBrightness != brightness) {
    state.currentBrightness = brightness;
    M5.Display.setBrightness(brightness);
    state.displayOn = (brightness > 0);
  }
}

void wakeDisplay() {
  state.recordActivity();
  if (!state.displayOn || state.currentBrightness != Config::BRIGHTNESS_ACTIVE) {
    setBrightness(Config::BRIGHTNESS_ACTIVE);
    // Redraw current screen if display was off
    if (!state.displayOn) {
      switch (state.currentScreen) {
        case AppState::MainMenu: renderMainMenu(); break;
        case AppState::IntervalMenu: renderIntervalMenu(); break;
        case AppState::ZoomMenu: renderZoomMenu(); break;
        case AppState::Running: renderRunningScreen(); break;
      }
    }
  }
}

void updatePowerState() {
  // Only apply power saving in Running state (menus stay active)
  if (state.currentScreen != AppState::Running) {
    return;
  }
  
  unsigned long idleTime = millis() - state.lastActivityTime;
  
  if (idleTime > Config::OFF_TIMEOUT_MS) {
    setBrightness(Config::BRIGHTNESS_OFF);
  } else if (idleTime > Config::DIM_TIMEOUT_MS) {
    setBrightness(Config::BRIGHTNESS_DIM);
  }
}

unsigned long getLoopDelay() {
  // Use slower polling when screen is off (saves CPU cycles)
  if (!state.displayOn) {
    return Config::SLEEP_LOOP_DELAY_MS;
  }
  return Config::LOOP_DELAY_MS;
}

// ============================================================================
// Display Utilities
// ============================================================================

int calculateTextSize(int baseSize, int zoomLevel) {
  return max(1, baseSize + zoomLevel - 1);
}

void setMenuItemColors(bool isSelected) {
  if (isSelected) {
    M5.Display.setTextColor(BLACK, Colors::HIGHLIGHT_BG);
  } else {
    M5.Display.setTextColor(Colors::DOS_GREEN, Colors::BACKGROUND);
  }
}

void setBatteryColors(int level) {
  if (level > BatteryThresholds::LEVEL_HIGH) {
    M5.Display.setTextColor(BLACK, GREEN);
  } else if (level > BatteryThresholds::LEVEL_MEDIUM) {
    M5.Display.setTextColor(BLACK, CYAN);
  } else if (level > BatteryThresholds::LEVEL_LOW) {
    M5.Display.setTextColor(BLACK, YELLOW);
  } else {
    M5.Display.setTextColor(WHITE, RED);
  }
}

void drawStatusBar() {
  M5.Display.fillRect(0, 0, M5.Display.width(), Config::STATUS_BAR_HEIGHT, Colors::DOS_GREEN);
  M5.Display.setTextSize(1);

  // Battery indicator
  M5.Display.setCursor(2, Layout::STATUS_BAR_TEXT_Y);
  int batteryLevel = M5.Power.getBatteryLevel();
  setBatteryColors(batteryLevel);
  M5.Display.printf("%2d%%", batteryLevel);

  // Zoom indicator
  M5.Display.setTextColor(BLACK, Colors::DOS_GREEN);
  M5.Display.setCursor(35, Layout::STATUS_BAR_TEXT_Y);
  M5.Display.print(state.getZoomLabel()[0]);

  // Interval indicator
  M5.Display.setCursor(55, Layout::STATUS_BAR_TEXT_Y);
  M5.Display.printf("%3s", state.getIntervalLabel());
}

void drawScreenTitle(const char* title, int textSizeBase = 2) {
  M5.Display.setTextSize(calculateTextSize(textSizeBase, state.textZoom));
  M5.Display.setTextColor(Colors::DOS_GREEN);
  M5.Display.setCursor(Layout::MARGIN_LEFT, Layout::TITLE_Y);
  M5.Display.println(title);
}

void prepareScreen() {
  M5.Display.fillScreen(Colors::BACKGROUND);
  drawStatusBar();
}

// ============================================================================
// Menu Rendering
// ============================================================================

template<typename T>
void drawMenuItems(const T* items, int itemCount, int selectedIndex, 
                   int visibleCount, const char* (*getLabel)(const T&)) {
  int startIdx = max(0, min(selectedIndex - 1, itemCount - visibleCount));
  int endIdx = min(itemCount, startIdx + visibleCount);
  int yPos = Layout::MENU_START_Y;

  M5.Display.setTextSize(calculateTextSize(2, state.textZoom));

  for (int i = startIdx; i < endIdx; i++) {
    M5.Display.setCursor(Layout::MARGIN_LEFT, yPos);
    setMenuItemColors(selectedIndex == i);
    M5.Display.printf(" %-8s ", getLabel(items[i]));
    yPos += Layout::MENU_ITEM_SPACING;
  }
}

void renderMainMenu() {
  prepareScreen();
  drawScreenTitle("JIGGLER");

  int yPos = Layout::MENU_START_Y;
  M5.Display.setTextSize(calculateTextSize(2, state.textZoom));

  for (int i = 0; i < MAIN_MENU_ITEMS_COUNT; i++) {
    M5.Display.setCursor(Layout::MARGIN_LEFT, yPos);
    setMenuItemColors(state.menuSelection == i);
    M5.Display.printf(" %-9s", MAIN_MENU_ITEMS[i]);
    yPos += Layout::MENU_ITEM_SPACING;
  }
}

void renderIntervalMenu() {
  prepareScreen();
  drawScreenTitle("INTERVAL");

  constexpr int VISIBLE_ITEMS = 4;
  int startIdx = max(0, min(state.intervalSelection - 1, INTERVAL_OPTIONS_COUNT - VISIBLE_ITEMS));
  int endIdx = min(INTERVAL_OPTIONS_COUNT, startIdx + VISIBLE_ITEMS);
  int yPos = Layout::MENU_START_Y;

  M5.Display.setTextSize(calculateTextSize(2, state.textZoom));

  for (int i = startIdx; i < endIdx; i++) {
    M5.Display.setCursor(Layout::MARGIN_LEFT, yPos);
    setMenuItemColors(state.intervalSelection == i);
    M5.Display.printf(" %-6s   ", INTERVAL_OPTIONS[i].label);
    yPos += Layout::MENU_ITEM_SPACING;
  }
}

void renderZoomMenu() {
  prepareScreen();
  drawScreenTitle("TEXT SIZE");

  int yPos = Layout::MENU_START_Y;
  M5.Display.setTextSize(calculateTextSize(2, state.textZoom));

  for (int i = 0; i < ZOOM_OPTIONS_COUNT; i++) {
    M5.Display.setCursor(Layout::MARGIN_LEFT, yPos);
    setMenuItemColors(state.textZoom == i);
    M5.Display.printf(" %-8s ", ZOOM_LABELS[i]);
    yPos += Layout::MENU_ITEM_SPACING;
  }
}

void renderRunningScreen() {
  prepareScreen();
  drawScreenTitle("RUNNING", 3);

  // Countdown display
  unsigned long elapsed = millis() - state.lastJiggleTime;
  unsigned long remaining = state.getInterval() - elapsed;

  M5.Display.setTextSize(calculateTextSize(4, state.textZoom));
  M5.Display.setCursor(Layout::MARGIN_LEFT, Layout::COUNTDOWN_Y);
  M5.Display.printf("%3lu s", remaining / 1000);

  // BLE connection status
  bool isConnected = bleMouse.isConnected();
  M5.Display.setTextSize(calculateTextSize(1, state.textZoom));
  M5.Display.setCursor(Layout::MARGIN_LEFT, Layout::BLE_STATUS_Y);
  M5.Display.setTextColor(isConnected ? Colors::DOS_GREEN : Colors::ERROR);
  M5.Display.print(isConnected ? "BLE CONNECTED" : "BLE OFFLINE");
}

void renderGoodbyeScreen() {
  M5.Display.fillScreen(Colors::BACKGROUND);
  M5.Display.setTextColor(WHITE);
  M5.Display.setTextSize(2);
  M5.Display.setCursor(20, 30);
  M5.Display.println("GOODBYE!");
}

// ============================================================================
// Persistence
// ============================================================================

void loadSettings() {
  preferences.begin(Config::PREFS_NAMESPACE, true);
  state.textZoom = preferences.getInt(Config::PREFS_KEY_ZOOM, 1);
  state.intervalSelection = preferences.getInt(Config::PREFS_KEY_INTERVAL, 3);
  preferences.end();
}

void saveZoomSetting() {
  preferences.begin(Config::PREFS_NAMESPACE, false);
  preferences.putInt(Config::PREFS_KEY_ZOOM, state.textZoom);
  preferences.end();
}

void saveIntervalSetting() {
  preferences.begin(Config::PREFS_NAMESPACE, false);
  preferences.putInt(Config::PREFS_KEY_INTERVAL, state.intervalSelection);
  preferences.end();
}

// ============================================================================
// Jiggler Logic
// ============================================================================

void performJiggle() {
  if (!bleMouse.isConnected()) {
    return;
  }

  int8_t movement = state.moveDirection * Config::JIGGLE_DISTANCE;
  bleMouse.move(movement, movement);
  delay(Config::JIGGLE_MOVE_DELAY_MS);
  bleMouse.move(-movement, -movement);

  state.moveDirection *= -1;
  state.lastJiggleTime = millis();
}

bool isJiggleTime() {
  return state.isRunning && (millis() - state.lastJiggleTime >= state.getInterval());
}

bool isDisplayUpdateTime() {
  if (millis() - state.lastDisplayUpdate >= Config::DISPLAY_UPDATE_INTERVAL_MS) {
    state.lastDisplayUpdate = millis();
    return true;
  }
  return false;
}

// ============================================================================
// State Transitions
// ============================================================================

void transitionTo(AppState newState) {
  state.currentScreen = newState;

  switch (newState) {
    case AppState::MainMenu:
      renderMainMenu();
      break;
    case AppState::IntervalMenu:
      renderIntervalMenu();
      break;
    case AppState::ZoomMenu:
      renderZoomMenu();
      break;
    case AppState::Running:
      state.isRunning = true;
      state.lastJiggleTime = millis();
      renderRunningScreen();
      break;
  }
}

void handleQuit() {
  renderGoodbyeScreen();
  delay(Config::GOODBYE_DELAY_MS);
  M5.Power.powerOff();
}

// ============================================================================
// Input Handlers
// ============================================================================

void handleMainMenuInput() {
  if (M5.BtnB.wasPressed()) {
    state.menuSelection = (state.menuSelection + 1) % MAIN_MENU_ITEMS_COUNT;
    renderMainMenu();
    return;
  }

  if (M5.BtnA.wasPressed()) {
    switch (static_cast<MainMenuAction>(state.menuSelection)) {
      case MainMenuAction::SetInterval:
        transitionTo(AppState::IntervalMenu);
        break;
      case MainMenuAction::Start:
        transitionTo(AppState::Running);
        break;
      case MainMenuAction::SetZoom:
        transitionTo(AppState::ZoomMenu);
        break;
      case MainMenuAction::Quit:
        handleQuit();
        break;
    }
  }
}

void handleIntervalMenuInput() {
  if (M5.BtnB.wasPressed()) {
    state.intervalSelection = (state.intervalSelection + 1) % INTERVAL_OPTIONS_COUNT;
    renderIntervalMenu();
    return;
  }

  if (M5.BtnA.wasPressed()) {
    saveIntervalSetting();
    transitionTo(AppState::MainMenu);
  }
}

void handleZoomMenuInput() {
  if (M5.BtnB.wasPressed()) {
    state.textZoom = (state.textZoom + 1) % ZOOM_OPTIONS_COUNT;
    renderZoomMenu();
    return;
  }

  if (M5.BtnA.wasPressed()) {
    saveZoomSetting();
    transitionTo(AppState::MainMenu);
  }
}

void handleRunningInput() {
  // Wake display on any button press
  if (M5.BtnA.wasPressed() || M5.BtnB.wasPressed()) {
    bool wasOff = !state.displayOn;
    wakeDisplay();
    
    // If display was off, consume this press just to wake
    if (wasOff) {
      return;
    }
  }
  
  if (M5.BtnA.wasPressed()) {
    state.isRunning = false;
    transitionTo(AppState::MainMenu);
    return;
  }

  if (isJiggleTime()) {
    performJiggle();
  }

  // Only update display if it's on
  if (state.displayOn && isDisplayUpdateTime()) {
    renderRunningScreen();
  }
  
  // Apply power saving (dim/off screen)
  updatePowerState();
}

// ============================================================================
// Main Entry Points
// ============================================================================

void setup() {
  auto cfg = M5.config();
  M5.begin(cfg);

  M5.Display.setRotation(Config::DISPLAY_ROTATION);
  M5.Display.setBrightness(Config::BRIGHTNESS_ACTIVE);
  M5.Display.fillScreen(Colors::BACKGROUND);
  M5.Display.setTextColor(WHITE);
  M5.Display.setTextSize(1);

  loadSettings();
  state.recordActivity(); // Initialize activity timer

  M5.Display.println("Starting BLE...");
  bleMouse.begin();
  delay(Config::BLE_INIT_DELAY_MS);

  renderMainMenu();
}

void loop() {
  M5.update();

  switch (state.currentScreen) {
    case AppState::MainMenu:
      handleMainMenuInput();
      break;
    case AppState::IntervalMenu:
      handleIntervalMenuInput();
      break;
    case AppState::ZoomMenu:
      handleZoomMenuInput();
      break;
    case AppState::Running:
      handleRunningInput();
      break;
  }

  delay(getLoopDelay());
}
