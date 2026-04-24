float ECG_amp = 0.0;
float ECG_comp = 0.0;

int prev_state = 0;
unsigned long last_R_time = 0;
unsigned long current_R_time = 0;
unsigned long RR_interval = 0;

float HR = 0.0;

const int N = 10;
float HR_array[N];
int beat_count = 0;

const unsigned long LRI = 1000;   // ms (60 BPM)
// const unsigned long LRI = 750;   // ms (80 BPM)
// const unsigned long LRI = 667;   // ms (90 BPM)
// const unsigned long LRI = 500;   // ms (120 BPM)
// const unsigned long LRI = 375;   // ms (160 BPM)
// const unsigned long LRI = 333;   // ms (180 BPM)

int fs = 200;

void setup() {
  Serial.begin(115200);
  pinMode(10, OUTPUT);   // pacing output
}

void loop() {

  ECG_amp = analogRead(A0);
  ECG_comp = analogRead(A1);

  ECG_amp = ECG_amp * 5.0 / 1024.0;
  ECG_comp = ECG_comp * 5.0 / 1024.0;

  int comp_state = (ECG_comp > 2.3);

  unsigned long now = millis();

  // Detect R-wave
  if (comp_state == 1 && prev_state == 0) {

    current_R_time = now;

    if (last_R_time != 0) {

      RR_interval = current_R_time - last_R_time;

      if (RR_interval > 0) {
        HR = 60000.0 / RR_interval;

        HR_array[beat_count] = HR;
        beat_count++;
      }

      if (beat_count == N) {

        float mean_HR = 0;
        for (int i = 0; i < N; i++) {
          mean_HR += HR_array[i];
        }
        mean_HR /= N;

        float std_HR = 0;
        for (int i = 0; i < N; i++) {
          std_HR += pow(HR_array[i] - mean_HR, 2);
        }
        std_HR = sqrt(std_HR / N);

        Serial.print("Avg HR: ");
        Serial.print(mean_HR);
        Serial.print(" BPM   Std HR: ");
        Serial.println(std_HR);

        beat_count = 0;
      }
    }

    last_R_time = current_R_time;
  }

  prev_state = comp_state;

  // VVI pacing logic
  if ((now - last_R_time) > LRI) {

    digitalWrite(10, HIGH);  // pacing pulse
    delay(10);                // pulse width (10 ms)
    digitalWrite(10, LOW);

    last_R_time = now;        // reset timer after pacing
  }

  delay(1000/fs);
}