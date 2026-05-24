#include <Wire.h>
#include <RTClib.h>
#include <BLEDevice.h>
#include <BLEServer.h>
#include <BLEUtils.h>
#include <BLE2902.h>
#include <Preferences.h>
#include <esp_sleep.h>

Preferences preferences;

BLEServer *pServer = nullptr;
BLECharacteristic *pCharacteristic = nullptr;
bool deviceConnected = false;

RTC_DS1307 rtc;

#define SERVICE_UUID        "4fafc201-1fb5-459e-8fcc-c5c9c331914b"
#define CHARACTERISTIC_UUID "beb5483e-36e1-4688-b7f5-ea07361b26a8"

#define BUTTON_PIN 4 // Botón para registrar un uso
#define SEND_BUTTON_PIN 12 // Botón para enviar datos via BLE
#define WAKEUP_PIN 25 // Pin para despertar el ESP32

#define MAX_TIMES 60

struct TimeRecord {
  int day;
  int month;
  int year;
  int hour;
  int minute;
  int second; // Nuevo campo para los segundos
};

TimeRecord timeRecords[MAX_TIMES];
int timesCount = 0;

void initNVS() {
  preferences.begin("inhaler", false); // Inicializa NVS para el namespace "inhaler"
  timesCount = preferences.getInt("timesCount", 0); // Recupera el número de registros almacenados
  for (int i = 0; i < timesCount; i++) {
    char key[15];
    sprintf(key, "record%d", i);
    String recordStr = preferences.getString(key, "");
    sscanf(recordStr.c_str(), "%d, %d, %d, %d, %d, %d", 
           &timeRecords[i].day, &timeRecords[i].month, &timeRecords[i].year, 
           &timeRecords[i].hour, &timeRecords[i].minute, &timeRecords[i].second);
  }
}

void writeTimeToNVS() {
  char key[15];
  char value[30];
  sprintf(key, "record%d", timesCount - 1);
  TimeRecord& record = timeRecords[timesCount - 1];
  sprintf(value, "%d, %d, %d, %d, %d, %d", record.day, record.month, record.year, 
          record.hour, record.minute, record.second);
  preferences.putString(key, value);
  preferences.putInt("timesCount", timesCount);
}

void clearNVS() {
  for (int i = 0; i < timesCount; i++) {
    char key[15];
    sprintf(key, "record%d", i);
    preferences.remove(key);
  }
  timesCount = 0;
  preferences.putInt("timesCount", timesCount);
}

// Clase para manejar los eventos de conexión y desconexión BLE
class MyServerCallbacks: public BLEServerCallbacks {
  void onConnect(BLEServer* pServer) {
    deviceConnected = true;
    Serial.println("Dispositivo conectado.");
    delay(100);
  };

  void onDisconnect(BLEServer* pServer) {
    deviceConnected = false;
    Serial.println("Dispositivo desconectado.");
    // Reinicia la publicidad BLE
    pServer->startAdvertising();
  }
};

void setup() {
  Serial.begin(115200);
  delay(500);
  pinMode(BUTTON_PIN, INPUT_PULLUP);
  pinMode(SEND_BUTTON_PIN, INPUT_PULLUP);
  pinMode(WAKEUP_PIN, INPUT_PULLUP);
  Wire.begin(21, 22); // Configura los pines SDA y SCL para el ESP32

  if (!rtc.begin()) {
    Serial.println("Couldn't find RTC");
    while (1);
  }

  initNVS(); // Lee los datos guardados en NVS

  // Configura el pin para despertar el ESP32
  esp_sleep_enable_ext0_wakeup(GPIO_NUM_25, 0); // Despierta cuando el pin GPIO5 se pone a GND

}

void loop() {

  if (digitalRead(BUTTON_PIN) == HIGH) {

    if (timesCount < MAX_TIMES) {

      DateTime now = rtc.now();
      timeRecords[timesCount].day = now.day();
      timeRecords[timesCount].month = now.month();
      timeRecords[timesCount].year = now.year();
      timeRecords[timesCount].hour = now.hour();
      timeRecords[timesCount].minute = now.minute();
      timeRecords[timesCount].second = now.second(); // Captura los segundos
      Serial.println("Horario guardado.");
      timesCount++;
      writeTimeToNVS(); // Guarda el nuevo registro en NVS      }
    } else {
      Serial.println("Almacenamiento de horarios lleno.");
    }
    delay(200); // Debounce
    while(digitalRead(BUTTON_PIN) == HIGH) delay(10); // Evita múltiples registros
  }

  if (digitalRead(SEND_BUTTON_PIN) == LOW) {
    delay(200); // Debounce

    Serial.println("Activando BLE y buscando dispositivos...");

    BLEDevice::init("Inhalador_5");
    pServer = BLEDevice::createServer();
    pServer->setCallbacks(new MyServerCallbacks()); // Asigna los callbacks de conexión/desconexión

    BLEService *pService = pServer->createService(SERVICE_UUID);
    pCharacteristic = pService->createCharacteristic(
                        CHARACTERISTIC_UUID,
                        BLECharacteristic::PROPERTY_READ |
                        BLECharacteristic::PROPERTY_WRITE |
                        BLECharacteristic::PROPERTY_NOTIFY
                      );
    pCharacteristic->addDescriptor(new BLE2902());

    pService->start();
    BLEAdvertising *pAdvertising = BLEDevice::getAdvertising();
    pAdvertising->addServiceUUID(SERVICE_UUID);
    pAdvertising->setScanResponse(false);
    pAdvertising->setMinPreferred(0x0);
    BLEDevice::startAdvertising();
    Serial.println("Esperando un cliente...");

    

    bool sentData = false;
    unsigned long startTime = millis();
    unsigned long endTime = startTime + 300000; // 5 minutos en milisegundos

    while (millis() < endTime) {
      if (digitalRead(BUTTON_PIN) == HIGH) {
        if (timesCount < MAX_TIMES) {
          DateTime now = rtc.now();
          timeRecords[timesCount].day = now.day();
          timeRecords[timesCount].month = now.month();
          timeRecords[timesCount].year = now.year();
          timeRecords[timesCount].hour = now.hour();
          timeRecords[timesCount].minute = now.minute();
          timeRecords[timesCount].second = now.second(); // Captura los segundos
          Serial.println("Horario guardado.");
          timesCount++;
          writeTimeToNVS(); // Guarda el nuevo registro en NVS
        } else {
          Serial.println("Almacenamiento de horarios lleno.");
        }
        delay(200); // Debounce
        while(digitalRead(BUTTON_PIN) == HIGH) delay(10); // Evita múltiples registros
      }
      if (deviceConnected) {
        delay(1500);
        for (int i = 0; i < timesCount; i++) {
          char timeStr[30]; // Aumenta el tamaño del buffer para incluir segundos
          sprintf(timeStr, "%d,%d,%d,%d,%d,%d", 
                  timeRecords[i].day, 
                  timeRecords[i].month, 
                  timeRecords[i].year, 
                  timeRecords[i].hour, 
                  timeRecords[i].minute,
                  timeRecords[i].second); // Incluye los segundos en la cadena
          Serial.print("Enviando horario: ");
          Serial.println(timeStr);
          pCharacteristic->setValue(timeStr);
          pCharacteristic->notify();
          delay(500); // Espera entre envíos
        }
        clearNVS(); // Limpia los registros de NVS después de enviar
        sentData = true;
        break;
      }
      delay(100); // Espera antes de intentar de nuevo
    }

    if (!sentData) {
      Serial.println("No se encontró un dispositivo BLE en los 5 minutos.");
    }
  }


  Serial.println("Entrando en modo Deep Sleep...");
  delay(1000); // Espera antes de entrar en deepsleep
  esp_deep_sleep_start();
  Serial.println("No deberia imprimir");
}
