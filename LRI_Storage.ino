#include <SPI.h>
#include <SD.h>

// define pins
#define SD_CS    10
#define PACE_PIN  9

// define variables
float ECG_amp = 0.0;
float ECG_comp = 0.0;

int prev_state = 0;
unsigned long last_R_time = 0;
unsigned long current_R_time = 0;
unsigned long RR_interval = 0;
unsigned long last_pace_time = 0;  // separate pacing timer

float HR = 0.0;

const int N = 1;
float HR_array[N];
int beat_count = 0;

const unsigned long LRI = 2500; // ms (60 BPM)

int fs = 200;

// file logging function
bool recording = false;

File logFile;

void logRow(unsigned long now, const char* event) {
  logFile = SD.open("log.csv", FILE_WRITE);
  if (logFile) {
    logFile.print(now);
    logFile.print(",");
    logFile.print(event);
    logFile.print(",");
    logFile.print(HR);
    logFile.print(",");
    logFile.print(RR_interval);
    logFile.print(",");
    logFile.println(ECG_amp);
    logFile.close();
  }
}

// check typed in command for SD write
void checkSerial() {
  if (Serial.available()) {
    String cmd = Serial.readStringUntil('\n');
    cmd.trim();
    cmd.toLowerCase();

    if (cmd == "start") {
      recording = true;

      // Overwrite file with fresh header
      SD.remove("log.csv");
      logFile = SD.open("log.csv", FILE_WRITE);
      if (logFile) {
        logFile.println("time_ms,event,HR,RR_interval,signal");
        logFile.close();
      }

      Serial.println("Recording started.");
    } else if (cmd == "stop") {
      recording = false;
      Serial.println("Recording stopped. Safe to remove SD.");
    } else {
      Serial.println("Unknown command. Use: start / stop");
    }
  }
}

void setup() {
  Serial.begin(115200);
  pinMode(SD_CS, OUTPUT);
  pinMode(PACE_PIN, OUTPUT);

  if (!SD.begin(SD_CS)) {
    Serial.println("SD init failed!");
    while (1);
  }

  Serial.println("SD ready. Type 'start' to begin recording.");
}

void loop() {
  checkSerial();

  ECG_amp  = analogRead(A0) * 5.0 / 1024.0;
  ECG_comp = analogRead(A1) * 5.0 / 1024.0;

  // R-wave detected when comparator crosses threshold
  int comp_state = (ECG_comp > 4.0);

  unsigned long now = millis();

  // -------- R-WAVE DETECTION --------
  // refractory period of 300ms prevents double-triggering within same beat
  if (comp_state == 1 && prev_state == 0) {
    current_R_time = now;

    if (last_R_time != 0) {
      RR_interval = current_R_time - last_R_time;

      if (RR_interval > 0) {
        HR = 60000.0 / RR_interval;

        // store in circular buffer
        HR_array[beat_count % N] = HR;
        beat_count++;

        // log only when HR is below target (natural bradycardia)
        if (recording && HR < 60.0) {
          logRow(now, "NATURAL_SLOW");
        }

        // print stats every N beats
        if (beat_count % N == 0) {
          float mean_HR = 0;
          for (int i = 0; i < N; i++) mean_HR += HR_array[i];
          mean_HR /= N;

          float std_HR = 0;
          for (int i = 0; i < N; i++) std_HR += pow(HR_array[i] - mean_HR, 2);
          std_HR = sqrt(std_HR / N);

          Serial.print("Avg HR: "); Serial.print(mean_HR);
          Serial.print(" BPM   Std HR: "); Serial.println(std_HR);
        }
      }
    }

    // update R-wave timer only on natural beats
    last_R_time = current_R_time;

    // reset pacing timer — natural beat resets the escape interval
    last_pace_time = current_R_time;
  }

  prev_state = comp_state;

  // -------- VVI PACING --------
  // fire only if no natural beat has occurred within LRI window
  // uses last_pace_time so pacing never corrupts last_R_time
  if ((now - last_pace_time) > LRI) {
    digitalWrite(PACE_PIN, HIGH);
    delay(10);
    digitalWrite(PACE_PIN, LOW);

    last_pace_time = now;  // only pacing timer updated, last_R_time untouched

    if (recording) {
      logRow(now, "PACED");
    }
  }

  delay(1000 / fs);
}