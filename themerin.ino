#include <Wire.h>
#include <Adafruit_MCP4725.h>
#include <SoftwareSerial.h>

Adafruit_MCP4725 dac;

const int IR_PIN = A0;       // Sensor para Notas (Pitch)
const int IR_VOL_PIN = A1;   // Sensor para Volumen

SoftwareSerial MiBT(5, 6);

int tonalidad = 3;  
int baseOctava = 4; 

const int freqsOctava3[] = {
  131, 139, 147, 156, 165, 175, 185, 196, 208, 220, 233, 247, 262
};

// Variables de control de audio
unsigned long lastToggleMicros = 0;
unsigned long halfPeriodMicros = 0; 
bool dacState = false;
uint16_t dacVolumeValue = 0; 

// VARIABLES PARA LOS FILTROS DE SUAVIZADO
float distPitchFiltrada = 0;
float distVolFiltrada = 0;
bool iniciarFiltros = true; // Nos ayuda a calibrar el inicio
const float ALPHA = 0.25;   // Factor de suavizado (Menor valor = más suave, pero más lento)

// Control de tiempo para sensores
unsigned long lastSensorMillis = 0;
const unsigned long SENSOR_INTERVAL = 40; // Un poco más rápido para compensar el filtro

// ==================================================
// MELODIAS AUTOMATICAS
// ==================================================
#define NOTE_C4  262
#define NOTE_D4  294
#define NOTE_E4  330
#define NOTE_F4  349
#define NOTE_G4  392
#define NOTE_A4  440
#define NOTE_B4  494
#define NOTE_C5  523
#define NOTE_REST 0

const int mel1_notes[] = {NOTE_C4, NOTE_C4, NOTE_G4, NOTE_G4, NOTE_A4, NOTE_A4, NOTE_G4, NOTE_REST, NOTE_F4, NOTE_F4, NOTE_E4, NOTE_E4, NOTE_D4, NOTE_D4, NOTE_C4, NOTE_REST};
const int mel1_dur[] =   {450,     450,     450,     450,     450,     450,     900,     100,       450,     450,     450,     450,     450,     450,     900,     100};
const int mel1_len = 16;

const int mel2_notes[] = {NOTE_E4, NOTE_E4, NOTE_F4, NOTE_G4, NOTE_G4, NOTE_F4, NOTE_E4, NOTE_D4, NOTE_C4, NOTE_C4, NOTE_D4, NOTE_E4, NOTE_E4, NOTE_D4, NOTE_D4, NOTE_REST};
const int mel2_dur[] =   {450,     450,     450,     450,     450,     450,     450,     450,     450,     450,     450,     450,     650,     250,     900,     100};
const int mel2_len = 16;

const int mel3_notes[] = {NOTE_G4, NOTE_E4, NOTE_F4, NOTE_G4, NOTE_C5, NOTE_B4, NOTE_A4, NOTE_G4, NOTE_REST, NOTE_F4, NOTE_E4, NOTE_E4, NOTE_D4, NOTE_C4, NOTE_REST};
const int mel3_dur[] =   {250,     250,     250,     500,     900,     250,     250,     900,     100,       450,     900,     250,     250,     900,     100};
const int mel3_len = 15;

bool isPlayingMelody = false;
int currentMelody = 0;
int noteIndex = 0;
unsigned long lastNoteMillis = 0;

void setup() {
  Serial.begin(9600);
  MiBT.begin(9600);
  dac.begin(0x60); 
  Wire.setClock(400000); 
}

void loop() {
  unsigned long currentMicros = micros();
  unsigned long currentMillis = millis();

  // ==================================================
  // 1. GENERACIÓN DE AUDIO (Prioridad máxima)
  // ==================================================
  if (halfPeriodMicros > 0 && dacVolumeValue > 0) {
    if (currentMicros - lastToggleMicros >= halfPeriodMicros) {
      lastToggleMicros = currentMicros;
      dacState = !dacState;
      
      if (dacState) {
        dac.setVoltage(dacVolumeValue, false);
      } else {
        dac.setVoltage(0, false);
      }
    }
  } else {
    if (dacState) {
      dac.setVoltage(0, false);
      dacState = false;
    }
  }

  // ==================================================
  // 2. LECTURA DE SENSORES CON FILTRADO DIGITAL
  // ==================================================
  if (currentMillis - lastSensorMillis >= SENSOR_INTERVAL) {
    lastSensorMillis = currentMillis;

    // A. LEER BLUETOOTH
    if (MiBT.available() >= 2) {
      char tipoComando = MiBT.read();
      char valorComando = MiBT.read();
      if (tipoComando == 'O') baseOctava = valorComando - '0';
      if (tipoComando == 'T') tonalidad = valorComando - '0';
      if (tipoComando == 'M') {
        currentMelody = valorComando - '0';
        if (currentMelody == 0) {
          isPlayingMelody = false;
          halfPeriodMicros = 0;
        } else {
          isPlayingMelody = true;
          noteIndex = 0;
          lastNoteMillis = currentMillis - 2000; // Forzar inicio inmediato
        }
      }
    }

    if (!isPlayingMelody) {
      // B. MEDIR Y FILTRAR VOLUMEN (A1)
      int valorAnalogicoVol = analogRead(IR_VOL_PIN);
      float voltajeVol = valorAnalogicoVol * (5.0 / 1023.0);
      int volumenPercent = 0; 

      if (voltajeVol > 0.42) {
        float distVolReal = 12.08 * pow(voltajeVol, -1.058);
        
        // Aplicar filtro paso bajo exponencial para el volumen
        if (iniciarFiltros) distVolFiltrada = distVolReal;
        else distVolFiltrada = (ALPHA * distVolReal) + ((1.0 - ALPHA) * distVolFiltrada);

        if (distVolFiltrada >= 4 && distVolFiltrada <= 30) {
          volumenPercent = map(distVolFiltrada, 4, 30, 0, 100);
          volumenPercent = constrain(volumenPercent, 0, 100);
        } else {
          volumenPercent = 0;
        }
      } else {
        volumenPercent = 0; 
      }

      dacVolumeValue = map(volumenPercent, 0, 100, 0, 1700); // Un pelín menos de 1800 para asegurar limpieza

      // C. MEDIR Y FILTRAR NOTA / PITCH (A0)
      int valorAnalogico = analogRead(IR_PIN);
      float voltaje = valorAnalogico * (5.0 / 1023.0);

      if (voltaje > 0.42 && volumenPercent > 0) { 
        float distPitchReal = 12.08 * pow(voltaje, -1.058);

        // Aplicar filtro paso bajo exponencial para las notas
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

          int offsets1[] = {0, 2, 4, 7, 9, 12};       
          int offsets2[] = {0, 3, 5, 7, 10, 12};      
          int offsets3[] = {0, 2, 4, 5, 7, 9, 11, 12}; 
          int offsets4[] = {0, 2, 3, 5, 7, 8, 10, 12}; 

          int frecuenciaFinal = 0;
          if (tonalidad == 1) frecuenciaFinal = freqsOctava3[offsets1[mapeoNotaIdx]];
          else if (tonalidad == 2) frecuenciaFinal = freqsOctava3[offsets2[mapeoNotaIdx]];
          else if (tonalidad == 3) frecuenciaFinal = freqsOctava3[offsets3[mapeoNotaIdx]];
          else if (tonalidad == 4) frecuenciaFinal = freqsOctava3[offsets4[mapeoNotaIdx]];

          if (baseOctava == 4) frecuenciaFinal *= 2;
          else if (baseOctava == 5) frecuenciaFinal *= 4;

          halfPeriodMicros = 500000UL / frecuenciaFinal;

          // --- IMPRESIÓN REGENERADA EN PUERTO SERIE ---
          Serial.print("Nota Dist: "); Serial.print((int)distPitchFiltrada);
          Serial.print("cm | Vol: "); Serial.print(volumenPercent); Serial.println("%");
          
        } else {
          halfPeriodMicros = 0;
        }
      } else {
        halfPeriodMicros = 0;
        iniciarFiltros = true; // Reseteamos el filtro si se retiran las manos
      }
    }
  }

  // ==================================================
  // 3. REPRODUCCIÓN DE MELODÍAS AUTOMÁTICAS
  // ==================================================
  if (isPlayingMelody) {
    int currentDur = 0;
    int currentFreq = 0;
    
    if (currentMelody == 1) { currentDur = mel1_dur[noteIndex]; currentFreq = mel1_notes[noteIndex]; }
    else if (currentMelody == 2) { currentDur = mel2_dur[noteIndex]; currentFreq = mel2_notes[noteIndex]; }
    else if (currentMelody == 3) { currentDur = mel3_dur[noteIndex]; currentFreq = mel3_notes[noteIndex]; }

    if (currentMillis - lastNoteMillis >= currentDur) {
      lastNoteMillis = currentMillis;
      noteIndex++;
      
      bool endOfMelody = false;
      if (currentMelody == 1 && noteIndex >= mel1_len) endOfMelody = true;
      if (currentMelody == 2 && noteIndex >= mel2_len) endOfMelody = true;
      if (currentMelody == 3 && noteIndex >= mel3_len) endOfMelody = true;
      
      if (endOfMelody) {
        isPlayingMelody = false;
        halfPeriodMicros = 0;
      } else {
        if (currentMelody == 1) currentFreq = mel1_notes[noteIndex];
        else if (currentMelody == 2) currentFreq = mel2_notes[noteIndex];
        else if (currentMelody == 3) currentFreq = mel3_notes[noteIndex];
      }
    }
    
    if (isPlayingMelody) {
      if (currentFreq == NOTE_REST) {
        halfPeriodMicros = 0;
      } else {
        halfPeriodMicros = 500000UL / currentFreq;
        dacVolumeValue = 1200; // Volumen constante moderado
      }
    }
  }
}