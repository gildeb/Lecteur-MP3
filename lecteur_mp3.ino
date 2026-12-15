#include <Arduino.h>
#include <SPI.h>
#include <SD.h>
#include <Audio.h>
#include <ESP32Encoder.h>
#include <vector>

// --- Broches ---
#define I2S_BCLK 5
#define I2S_LRC  6
#define I2S_DOUT 7
#define SD_SCK   12
#define SD_MISO  13
#define SD_MOSI  11
#define SD_CS    10
#define ENC_A    15
#define ENC_B    16
#define ENC_SW   17
#define BTN_NEXT 18
#define BTN_PREV 8

// --- Réglages ---
const int VOLUME_MAX = 14;   // sur 21 : plafond pour protéger l'audition
const int VOLUME_INIT = 8;

Audio audio;
ESP32Encoder encoder;
std::vector<String> playlist;
int current = 0;
int volume = VOLUME_INIT;
bool paused = false;

// Bouton avec anti-rebond
struct Button {
  uint8_t pin;
  bool lastState = HIGH;
  uint32_t lastChange = 0;
  bool pressed() {
    bool s = digitalRead(pin);
    if (s != lastState && millis() - lastChange > 30) {
      lastChange = millis();
      lastState = s;
      if (s == LOW) return true;
    }
    return false;
  }
};
Button btnEnc{ENC_SW}, btnNext{BTN_NEXT}, btnPrev{BTN_PREV};

void scanPlaylist() {
  File dir = SD.open("/podcasts");
  if (!dir) { Serial.println("Dossier /podcasts introuvable"); return; }
  while (File f = dir.openNextFile()) {
    String name = f.name();
    if (!f.isDirectory() && name.endsWith(".mp3") && !name.startsWith("."))
      playlist.push_back("/podcasts/" + name);
    f.close();
  }
  dir.close();
  std::sort(playlist.begin(), playlist.end());
  Serial.printf("%d episode(s) trouve(s)\n", (int)playlist.size());
}

void playTrack(int i) {
  if (playlist.empty()) return;
  current = (i + playlist.size()) % playlist.size();
  Serial.println("Lecture : " + playlist[current]);
  audio.connecttoFS(SD, playlist[current].c_str());
  paused = false;
}

void setup() {
  Serial.begin(115200);
  pinMode(ENC_SW, INPUT_PULLUP);
  pinMode(BTN_NEXT, INPUT_PULLUP);
  pinMode(BTN_PREV, INPUT_PULLUP);

  ESP32Encoder::useInternalWeakPullResistors = puType::up;
  encoder.attachHalfQuad(ENC_A, ENC_B);
  encoder.clearCount();

  SPI.begin(SD_SCK, SD_MISO, SD_MOSI, SD_CS);
  if (!SD.begin(SD_CS, SPI, 20000000)) {
    Serial.println("Echec montage SD");
    while (true) delay(1000);
  }

  audio.setPinout(I2S_BCLK, I2S_LRC, I2S_DOUT);
  audio.setVolume(volume);

  scanPlaylist();
  playTrack(0);
}

void loop() {
  audio.loop();   // à appeler le plus souvent possible, sans delay()

  // Volume via l'encodeur (ajuster le diviseur selon les crans de votre modèle)
  int32_t steps = encoder.getCount() / 2;
  if (steps != 0) {
    encoder.clearCount();
    volume = constrain(volume + steps, 0, VOLUME_MAX);
    audio.setVolume(volume);
    Serial.printf("Volume : %d\n", volume);
  }

  if (btnEnc.pressed()) { audio.pauseResume(); paused = !paused; }
  if (btnNext.pressed()) playTrack(current + 1);
  if (btnPrev.pressed()) playTrack(current - 1);

  // Passage automatique à l'épisode suivant en fin de lecture
  if (!paused && !audio.isRunning() && !playlist.empty()) {
    playTrack(current + 1);
  }
}