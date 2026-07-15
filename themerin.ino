#include <Wire.h>
#include <Adafruit_MCP4725.h>
#include <SoftwareSerial.h>
#include <avr/pgmspace.h>
#include <LiquidCrystal_I2C.h>

Adafruit_MCP4725 dac;
LiquidCrystal_I2C lcd(0x27, 16, 2);

const int IR_PIN = A0;       // Sensor para Notas (Pitch)
const int IR_VOL_PIN = A1;   // Sensor para Volumen

// LEDs indicadores de Octava
const int LED_OCT3 = 8;
const int LED_OCT4 = 9;
const int LED_OCT5 = 10;

SoftwareSerial MiBT(5, 6);

int tonalidad = 3;  
int baseOctava = 4; 

const int freqsOctava3[] = {
  131, 139, 147, 156, 165, 175, 185, 196, 208, 220, 233, 247, 262
};

const int offsets1[] = {0, 2, 4, 7, 9, 12};       
const int offsets2[] = {0, 3, 5, 7, 10, 12};      
const int offsets3[] = {0, 2, 4, 5, 7, 9, 11, 12}; 
const int offsets4[] = {0, 2, 3, 5, 7, 8, 10, 12}; 
const int* const escalasList[] = {offsets1, offsets2, offsets3, offsets4};

unsigned long lastToggleMicros = 0;
unsigned long halfPeriodMicros = 0; 
bool dacState = false;
uint16_t dacVolumeValue = 0; 

float distPitchFiltrada = 0;
float distVolFiltrada = 0;
bool iniciarFiltros = true; 
const float ALPHA = 0.15;   

unsigned long lastSensorMillis = 0;
const unsigned long SENSOR_INTERVAL = 40; 

int lastDisplayedModo = -1;
int lastDisplayedOctava = -1;
int lastDisplayedFreq = -1;

#define NOTE_C4   262
#define NOTE_D4   294
#define NOTE_E4   330
#define NOTE_F4   349
#define NOTE_G4   392
#define NOTE_A4   440
#define NOTE_B4   494
#define NOTE_C5   523
#define NOTE_REST 0

#define NOTE_CS5  554
#define NOTE_D5   587
#define NOTE_DS5  622
#define NOTE_E5   659
#define NOTE_F5   698
#define NOTE_FS5  740
#define NOTE_G5   784
#define NOTE_GS5  831
#define NOTE_A5   880
#define NOTE_AS5  932
#define NOTE_B5   988

const int mel1_notes[] PROGMEM = {NOTE_C4, NOTE_C4, NOTE_G4, NOTE_G4, NOTE_A4, NOTE_A4, NOTE_G4, NOTE_REST, NOTE_F4, NOTE_F4, NOTE_E4, NOTE_E4, NOTE_D4, NOTE_D4, NOTE_C4, NOTE_REST,
                                  NOTE_G4, NOTE_G4, NOTE_F4, NOTE_F4, NOTE_E4, NOTE_E4, NOTE_D4, NOTE_REST, NOTE_G4, NOTE_G4, NOTE_F4, NOTE_F4, NOTE_E4, NOTE_E4, NOTE_D4, NOTE_REST,
                                  NOTE_C4, NOTE_C4, NOTE_G4, NOTE_G4, NOTE_A4, NOTE_A4, NOTE_G4, NOTE_REST, NOTE_F4, NOTE_F4, NOTE_E4, NOTE_E4, NOTE_D4, NOTE_D4, NOTE_C4, NOTE_REST};
const int mel1_dur[] PROGMEM =   {450,     450,     450,     450,     450,     450,     900,     100,      450,     450,     450,     450,     450,     450,     900,     100,
                                  450,     450,     450,     450,     450,     450,     900,     100,      450,     450,     450,     450,     450,     450,     900,     100,
                                  450,     450,     450,     450,     450,     450,     900,     100,      450,     450,     450,     450,     450,     450,     900,     100};
const int mel1_len = 48;

const int mel2_notes[] PROGMEM = {NOTE_E4, NOTE_E4, NOTE_F4, NOTE_G4, NOTE_G4, NOTE_F4, NOTE_E4, NOTE_D4, NOTE_C4, NOTE_C4, NOTE_D4, NOTE_E4, NOTE_E4, NOTE_D4, NOTE_D4, NOTE_REST,
                                  NOTE_E4, NOTE_E4, NOTE_F4, NOTE_G4, NOTE_G4, NOTE_F4, NOTE_E4, NOTE_D4, NOTE_C4, NOTE_C4, NOTE_D4, NOTE_E4, NOTE_D4, NOTE_C4, NOTE_C4, NOTE_REST,
                                  NOTE_D4, NOTE_D4, NOTE_E4, NOTE_C4, NOTE_D4, NOTE_E4, NOTE_F4, NOTE_E4, NOTE_C4, NOTE_D4, NOTE_E4, NOTE_F4, NOTE_E4, NOTE_D4, NOTE_C4, NOTE_D4, NOTE_G4, NOTE_REST,
                                  NOTE_E4, NOTE_E4, NOTE_F4, NOTE_G4, NOTE_G4, NOTE_F4, NOTE_E4, NOTE_D4, NOTE_C4, NOTE_C4, NOTE_D4, NOTE_E4, NOTE_D4, NOTE_C4, NOTE_C4, NOTE_REST};
const int mel2_dur[] PROGMEM =   {450,     450,     450,     450,     450,     450,     450,     450,     450,     450,     450,     450,     675,     225,     900,     100,
                                  450,     450,     450,     450,     450,     450,     450,     450,     450,     450,     450,     450,     675,     225,     900,     100,
                                  450,     450,     450,     450,     450,     225,     225,     450,     450,     450,     225,     225,     450,     450,     450,     450,     900,     100, 
                                  450,     450,     450,     450,     450,     450,     450,     450,     450,     450,     450,     450,     675,     225,     900,     100};
const int mel2_len = 66;

const int mel3_notes[] PROGMEM = {
  NOTE_G4, 0, NOTE_G4, 0, NOTE_G4, 0, NOTE_G4, 0, NOTE_A4, 0, NOTE_E4, 0, NOTE_G4, 0, NOTE_G4, 0, NOTE_C5, 0, NOTE_D5, 0,
  NOTE_E5, 0, NOTE_E5, 0, NOTE_E5, 0, NOTE_D5, 0, NOTE_D5, 0, NOTE_C5, 0, NOTE_C5, 0,
  NOTE_E5, 0, NOTE_E5, 0, NOTE_F5, 0, NOTE_E5, 0, NOTE_E5, 0, NOTE_E5, 0, NOTE_D5, 0,
  NOTE_E5, 0, NOTE_D5, 0, NOTE_D5, 0, NOTE_C5, 0, NOTE_REST, NOTE_G4, 0, NOTE_G4, 0,
  NOTE_G4, 0, NOTE_G4, 0, NOTE_G4, 0, NOTE_A4, 0, NOTE_C5, 0, NOTE_G4, 0,
  NOTE_G4, 0, NOTE_C5, 0, NOTE_D5, 0, NOTE_D5, 0, NOTE_E5, 0, NOTE_E5, 0, NOTE_D5, 0, NOTE_D5, 0, NOTE_C5, 0, NOTE_C5, 0, NOTE_C5, 0,
  NOTE_E5, 0, NOTE_E5, 0, NOTE_F5, 0, NOTE_E5, 0, NOTE_E5, 0, NOTE_E5, 0, NOTE_D5, 0,
  NOTE_E5, 0, NOTE_D5, 0, NOTE_D5, 0, NOTE_C5, 0,
  NOTE_E5, 0, NOTE_D5, 0, NOTE_C5, 0, NOTE_E5, 0, NOTE_G5, 0, NOTE_A5, 0,
  NOTE_G5, 0, NOTE_G5, 0, NOTE_G5, 0, NOTE_E5, 0, NOTE_D5, 0, NOTE_C5, 0, NOTE_A4, 0, NOTE_G4, 0, NOTE_E5, 0, NOTE_C5, 0,
  NOTE_E5, 0, NOTE_E5, 0, NOTE_F5, 0, NOTE_E5, 0, NOTE_E5, 0, NOTE_D5, 0,
  NOTE_E5, 0, NOTE_D5, 0, NOTE_D5, 0, NOTE_C5, 0,
  NOTE_E4, 0, NOTE_G4, 0,
  NOTE_D5, 0, NOTE_C5, 0,
  NOTE_E5, 0, NOTE_D5, 0, NOTE_C5, 0
};

const int mel3_dur[] PROGMEM = {
  170, 55,  170, 55,  340, 110, 170, 55,  170, 55,  340, 110, 170, 55,  170, 55,  340, 110, 340, 110,
  340, 110, 170, 55,  170, 55,  340, 110, 170, 55,  170, 55,  680, 220, 
  340, 110, 170, 55,  170, 55,  340, 110, 170, 55,  170, 55,  680, 220, 
  340, 110, 170, 55,  170, 55,  680, 220, 450,      170, 55,  170, 55, 
  340, 110, 170, 55,  170, 55,  340, 110, 340, 110, 680, 220, 
  340, 110, 170, 55,  170, 55,  340, 110, 170, 55,  170, 55,  340, 110, 170, 55,  170, 55,  340, 110, 680, 220, 
  340, 110, 170, 55,  170, 55,  340, 110, 170, 55,  170, 55,  680, 220, 
  340, 110, 170, 55,  170, 55,  680, 220, 
  340, 110, 340, 110, 680, 220, 340, 110, 340, 110, 680, 220, 
  340, 110, 170, 55,  170, 55,  1350, 450, 340, 110, 340, 110, 340, 110, 340, 110, 680, 220, 680, 220, 
  340, 110, 340, 110, 680, 220, 340, 110, 340, 110, 680, 220, 
  340, 110, 170, 55,  170, 55,  680, 220, 
  680, 220, 1350, 450, 
  340, 110, 340, 110, 
  680, 220, 340, 110, 340, 110
};

const int mel3_len = 183; 

const int* const all_mel_notes[] = {mel1_notes, mel2_notes, mel3_notes};
const int* const all_mel_durs[] = {mel1_dur, mel2_dur, mel3_dur};
const int all_mel_lens[] = {mel1_len, mel2_len, mel3_len};

bool isPlayingMelody = false;
int currentMelody = 0;
int noteIndex = 0;
unsigned long lastNoteMillis = 0;

// Función optimizada que convierte cualquier frecuencia (estándar o calculada) a Texto
const char* getNoteFromFreq(int f) {
  if (f < 10) return "Silencio";
  if (f >= 130 && f <= 132 || f >= 261 && f <= 263 || f >= 522 && f <= 525) return "Do ";
  if (f >= 138 && f <= 140 || f >= 276 && f <= 279 || f >= 553 && f <= 557) return "Do#";
  if (f >= 146 && f <= 148 || f >= 293 && f <= 295 || f >= 586 && f <= 589) return "Re ";
  if (f >= 155 && f <= 157 || f >= 310 && f <= 313 || f >= 621 && f <= 625) return "Re#";
  if (f >= 164 && f <= 166 || f >= 329 && f <= 331 || f >= 658 && f <= 661) return "Mi ";
  if (f >= 174 && f <= 176 || f >= 348 && f <= 351 || f >= 697 && f <= 701) return "Fa ";
  if (f >= 184 && f <= 186 || f >= 369 && f <= 371 || f >= 739 && f <= 741) return "Fa#";
  if (f >= 195 && f <= 197 || f >= 391 && f <= 393 || f >= 783 && f <= 785) return "Sol";
  if (f >= 207 && f <= 209 || f >= 414 && f <= 417 || f >= 830 && f <= 833) return "Sol#";
  if (f >= 219 && f <= 221 || f >= 439 && f <= 441 || f >= 879 && f <= 881) return "La ";
  if (f >= 232 && f <= 234 || f >= 465 && f <= 467 || f >= 931 && f <= 933) return "La#";
  if (f >= 246 && f <= 248 || f >= 493 && f <= 495 || f >= 987 && f <= 989) return "Si ";
  return "---";
}

void updateOctaveLEDs() {
  digitalWrite(LED_OCT3, baseOctava == 3 ? HIGH : LOW);
  digitalWrite(LED_OCT4, baseOctava == 4 ? HIGH : LOW);
  digitalWrite(LED_OCT5, baseOctava == 5 ? HIGH : LOW);
}

void setup() {
  pinMode(LED_OCT3, OUTPUT);
  pinMode(LED_OCT4, OUTPUT);
  pinMode(LED_OCT5, OUTPUT);

  lcd.init();
  lcd.backlight();
  lcd.setCursor(0, 0);
  lcd.print("Theremin IR");
  delay(1000);
  lcd.clear();

  updateOctaveLEDs();

  MiBT.begin(9600);
  dac.begin(0x60); 
  Wire.setClock(400000); 
}

void loop() {
  unsigned long currentMicros = micros();
  unsigned long currentMillis = millis();

  // 1. GENERACION DE AUDIO (Prioridad maxima, NUNCA INTERRUMPIR)
  if (halfPeriodMicros > 0 && dacVolumeValue > 0) {
    if (currentMicros - lastToggleMicros >= halfPeriodMicros) {
      lastToggleMicros = currentMicros;
      dacState = !dacState;
      if (dacState) dac.setVoltage(dacVolumeValue, false);
      else dac.setVoltage(0, false);
    }
  } else {
    if (dacState) {
      dac.setVoltage(0, false);
      dacState = false;
    }
  }

  // 2. ACTUALIZACION INTELIGENTE DE PANTALLA LCD (Actualiza solo si cambia la nota o modo)
  int currentModo = isPlayingMelody ? currentMelody : 0;
  int currentFreqToDisplay = (halfPeriodMicros == 0) ? 0 : (500000UL / halfPeriodMicros);
  bool lcdUpdated = false;

  if (currentModo != lastDisplayedModo || baseOctava != lastDisplayedOctava) {
    lcd.setCursor(0, 0);
    if (currentModo > 0) {
      lcd.print("Auto M"); lcd.print(currentModo);
    } else {
      lcd.print("Manual  ");
    }
    lcd.print(" Oct:"); lcd.print(baseOctava); lcd.print("  ");
    
    lastDisplayedModo = currentModo;
    lastDisplayedOctava = baseOctava;
    lcdUpdated = true;
  }

  if (currentFreqToDisplay != lastDisplayedFreq) {
    lcd.setCursor(0, 1);
    if (currentFreqToDisplay == 0) {
      lcd.print("Nota: Silencio  ");
    } else {
      lcd.print("Nota: "); 
      lcd.print(getNoteFromFreq(currentFreqToDisplay)); 
      lcd.print("          ");
    }
    lastDisplayedFreq = currentFreqToDisplay;
    lcdUpdated = true;
  }

  // Previene que la pausa causada por el I2C del LCD deforme la fase de la onda sonora
  if (lcdUpdated) {
    lastToggleMicros = micros();
  }

  // 3. LECTURA DE SENSORES Y BLUETOOTH
  if (currentMillis - lastSensorMillis >= SENSOR_INTERVAL) {
    lastSensorMillis = currentMillis;

    if (MiBT.available() >= 2) {
      char tipoComando = MiBT.read();
      char valorComando = MiBT.read();
      if (tipoComando == 'O') {
        baseOctava = valorComando - '0';
        updateOctaveLEDs();
      }
      if (tipoComando == 'T') tonalidad = valorComando - '0';
      if (tipoComando == 'M') {
        currentMelody = valorComando - '0';
        if (currentMelody <= 0 || currentMelody > 3) {
          isPlayingMelody = false;
          halfPeriodMicros = 0;
          dacVolumeValue = 0;
        } else {
          isPlayingMelody = true;
          noteIndex = 0;
          lastNoteMillis = currentMillis; 
        }
      }
    }

    if (!isPlayingMelody) {
      int valorAnalogicoVol = analogRead(IR_VOL_PIN);
      float voltajeVol = valorAnalogicoVol * (5.0 / 1023.0);
      int volumenPercent = 0; 

      if (voltajeVol > 0.42) {
        float distVolReal = 12.08 * pow(voltajeVol, -1.058);
        if (iniciarFiltros) distVolFiltrada = distVolReal;
        else distVolFiltrada = (ALPHA * distVolReal) + ((1.0 - ALPHA) * distVolFiltrada);

        if (distVolFiltrada >= 4 && distVolFiltrada <= 30) {
          volumenPercent = map(distVolFiltrada, 4, 30, NOTE_REST, 100);
          volumenPercent = constrain(volumenPercent, NOTE_REST, 100);
        } else {
          volumenPercent = 0;
        }
      } else {
        volumenPercent = 0; 
      }

      dacVolumeValue = map(volumenPercent, NOTE_REST, 100, NOTE_REST, 1700);

      int valorAnalogico = analogRead(IR_PIN);
      float voltaje = valorAnalogico * (5.0 / 1023.0);

      if (voltaje > 0.42 && volumenPercent > 0) { 
        float distPitchReal = 12.08 * pow(voltaje, -1.058);

        if (iniciarFiltros) {
          distPitchFiltrada = distPitchReal;
          iniciarFiltros = false;
        } else {
          distPitchFiltrada = (ALPHA * distPitchReal) + ((1.0 - ALPHA) * distPitchFiltrada);
        }

        if (distPitchFiltrada >= 4 && distPitchFiltrada <= 30) {
          int numNotas = (tonalidad <= 2) ? 6 : 8;
          int mapeoNotaIdx = (distPitchFiltrada - 4) / (26.0 / numNotas);
          if (mapeoNotaIdx >= numNotas) mapeoNotaIdx = numNotas - 1;

          int frecuenciaFinal = freqsOctava3[ escalasList[tonalidad - 1][mapeoNotaIdx] ];
          frecuenciaFinal = frecuenciaFinal << (baseOctava - 3); 

          halfPeriodMicros = 500000UL / frecuenciaFinal;
        } else {
          halfPeriodMicros = 0;
        }
      } else {
        halfPeriodMicros = 0;
        iniciarFiltros = true; 
      }
    }
  }

  // 4. REPRODUCCION DE MELODIAS AUTOMATICAS
  if (isPlayingMelody) {
    int melIdx = currentMelody - 1; 
    
    int currentDur = pgm_read_word_near(&(all_mel_durs[melIdx][noteIndex])); 
    int currentFreq = pgm_read_word_near(&(all_mel_notes[melIdx][noteIndex])); 
    int maxLen = all_mel_lens[melIdx];

    if (currentFreq == 0) {
      halfPeriodMicros = 0; 
    } else {
      halfPeriodMicros = 500000UL / currentFreq;
      dacVolumeValue = 950;
    }

    if (currentMillis - lastNoteMillis >= currentDur) {
      lastNoteMillis = currentMillis;
      noteIndex++;
      
      if (noteIndex >= maxLen) {
        isPlayingMelody = false;
        halfPeriodMicros = 0;
        dacVolumeValue = 0;
      }
    }
  }
}