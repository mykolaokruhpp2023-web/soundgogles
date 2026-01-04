Mykola Okrug✙, [11-Dec-25 21:58]
#include <arduinoFFT.h> 

// ===== Конфігурація Пінів ESP32-C3 =====
#define MIC_LEFT_PIN     1   
#define MIC_RIGHT_PIN    2   

#define RED_LEFT_PIN     10 
#define RED_RIGHT_PIN    9
#define YELLOW_LEFT_PIN  8 
#define YELLOW_RIGHT_PIN 7

// ===== Налаштування DSP та Буферів =====
#define SAMPLE_RATE 8000          // Частота дискретизації (Гц)
#define SAMPLES 512               // Розмір буфера для FFT 
#define SAMPLING_PERIOD_US (1000000 / SAMPLE_RATE) 

// --- ПОРОГИ  ---
#define THRESHOLD_CAR_RED 2000    // Поріг для надгучного сигналу (Червоний)
#define THRESHOLD_NOISE 200        // Мінімальний поріг для початку FFT-аналізу
#define THRESHOLD_MAGNITUDE 500   // Поріг магнітуди FFT для виявлення ТОНУ (Жовтий)

// Діапазон частот для ЦІЛЬОВОГО ТОНУ (Навколо 800 Гц)
#define FREQUENCY_TARGET_MIN 400  
#define FREQUENCY_TARGET_MAX 1200 

// --- СТРУКТУРА РЕЗУЛЬТАТІВ ---
struct SoundResult {
  long max_amplitude;
  bool target_tone_detected;
};

// Змінні для збереження результатів L та R каналів
SoundResult resultL;
SoundResult resultR;

// Буфери для FFT
double vReal[SAMPLES]; 
double vImag[SAMPLES]; 

// Ініціалізація об'єкта FFT
ArduinoFFT FFT = ArduinoFFT(vReal, vImag, (uint16_t)SAMPLES, (double)SAMPLE_RATE);

// ===== Утиліти =====

void setupLEDs() {
  pinMode(RED_LEFT_PIN, OUTPUT);
  pinMode(RED_RIGHT_PIN, OUTPUT);
  pinMode(YELLOW_LEFT_PIN, OUTPUT);
  pinMode(YELLOW_RIGHT_PIN, OUTPUT);
  // Встановлення початкового стану
  digitalWrite(RED_LEFT_PIN, LOW);
  digitalWrite(RED_RIGHT_PIN, LOW);
  digitalWrite(YELLOW_LEFT_PIN, LOW);
  digitalWrite(YELLOW_RIGHT_PIN, LOW);
}


void processSound(int mic_pin, SoundResult* result, bool is_left) {
  
  unsigned long start_time = micros();
  long max_amplitude = 0;
  
  // 1. Збір даних та визначення пікової амплітуди
  for (int i = 0; i < SAMPLES; i++) {
    int value = analogRead(mic_pin); 
    int amplitude = abs(value - 2048); 
    if (amplitude > max_amplitude) {
      max_amplitude = amplitude;
    }
    vReal[i] = (double)value; 
    vImag[i] = 0;
    while (micros() - start_time < SAMPLING_PERIOD_US) {
    }
    start_time += SAMPLING_PERIOD_US;
  }
  
  result->max_amplitude = max_amplitude;
  result->target_tone_detected = false;

  Serial.print(is_left ? "L | " : "R | ");
  Serial.print("Amp(Raw): "); Serial.print(max_amplitude);

  // 2. Виявлення ЦІЛЬОВОГО ТОНУ (ЧАСТОТА -> ЖОВТИЙ)
  if (max_amplitude > THRESHOLD_NOISE && max_amplitude < THRESHOLD_CAR_RED) {
    
    FFT.dcRemoval(); 
    FFT.windowing(FFT_WIN_TYP_HAMMING, FFT_FORWARD); 
    FFT.compute(FFT_FORWARD); 
    FFT.complexToMagnitude(); 
    
    double peak_magnitude = 0;
    int peak_index = 0;
    
    for (int i = 2; i < SAMPLES / 2; i++) {
      if (vReal[i] > peak_magnitude) {
        peak_magnitude = vReal[i];
        peak_index = i;
      }
    }
    
    double peak_freq = (double)peak_index * (double)SAMPLE_RATE / (double)SAMPLES;

    Serial.print(" Freq: "); Serial.print(peak_freq);
    Serial.print("Hz Mag: "); Serial.print(peak_magnitude);
    
    // Фільтр: Перевіряємо МАГНІТУДУ та діапазон частот
    if (peak_magnitude > THRESHOLD_MAGNITUDE && 
        peak_freq >= FREQUENCY_TARGET_MIN && 
        peak_freq <= FREQUENCY_TARGET_MAX) {
      
      result->target_tone_detected = true;
      Serial.print(" -> TONE DETECTED");
    }
  }
  Serial.println("");
}


/
 * @brief Порівнює результати L та R каналів і активує світлодіоди.
 * @details Використовує амплітуду для визначення напрямку.
 */
void compareAndActivateLEDs() {
  
  // 1. Пріоритет 1: Надгучний Сигнал (ЧЕРВОНИЙ)
  // Використовуємо THRESHOLD_CAR_RED для активації.
  
  if (resultL.max_amplitude > THRESHOLD_CAR_RED || resultR.max_amplitude > THRESHOLD_CAR_RED) {
    
    // Якщо обидва канали гучні (наприклад, звук спереду), обираємо гучніший
    if (resultL.max_amplitude > resultR.max_amplitude) {
      digitalWrite(RED_LEFT_PIN, HIGH);

Mykola Okrug✙, [11-Dec-25 21:58]
digitalWrite(RED_RIGHT_PIN, LOW); // ВИКЛЮЧАЄМО ІНШИЙ ЧЕРВОНИЙ
      Serial.println(">>> CAR HORN: LEFT <===");
    } else {
      digitalWrite(RED_RIGHT_PIN, HIGH);
      digitalWrite(RED_LEFT_PIN, LOW); // ВИКЛЮЧАЄМО ІНШИЙ ЧЕРВОНИЙ
      Serial.println(">>> CAR HORN: RIGHT ==>");
    }
    // Якщо Червоний активовано, Жовтий не потрібен
    digitalWrite(YELLOW_LEFT_PIN, LOW);
    digitalWrite(YELLOW_RIGHT_PIN, LOW);
    return; // Завершуємо, пріоритет виконано
  }
  
  // 2. Пріоритет 2: Цільовий Тон (ЖОВТИЙ)
  
  // Активація Жовтого (якщо був виявлений тон)
  if (resultL.target_tone_detected) {
    digitalWrite(YELLOW_LEFT_PIN, HIGH);
    Serial.println(">>> TONE: YELLOW LEFT ON");
  } else {
    digitalWrite(YELLOW_LEFT_PIN, LOW);
  }

  if (resultR.target_tone_detected) {
    digitalWrite(YELLOW_RIGHT_PIN, HIGH);
    Serial.println(">>> TONE: YELLOW RIGHT ON");
  } else {
    digitalWrite(YELLOW_RIGHT_PIN, LOW);
  }
  
  // Якщо Жовтий увімкнено, Червоний має бути вимкнений
  digitalWrite(RED_LEFT_PIN, LOW);
  digitalWrite(RED_RIGHT_PIN, LOW);
}


// ===== SETUP та LOOP =====

void setup() {
  // Використовуємо 115200 для кращої стабільності монітора послідовного порту
  Serial.begin(115200); 
  delay(1000);
  setupLEDs();
  
  analogReadResolution(12); // Встановлення 12-бітної роздільної здатності для ESP32
  
  Serial.println("Sound Detector System Online. Ready for directional analysis.");
  Serial.println("------------------------");
}

void loop() {
  // --- Етап 1: Збір та Аналіз ---
  // Читаємо L-канал
  processSound(MIC_LEFT_PIN, &resultL, true); 
  
  // Читаємо R-канал
  processSound(MIC_RIGHT_PIN, &resultR, false); 
  
  // --- Етап 2: Порівняння та Реакція (Затримка на час аналізу) ---
  // Рішення приймається лише після того, як обидва канали проаналізовані в цьому циклі.
  compareAndActivateLEDs();
  
  // Мінімальна затримка, щоб код встигав реагувати.
  delay(100); 
}
