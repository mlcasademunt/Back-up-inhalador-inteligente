#include <Wire.h>
#include <RTClib.h>

RTC_DS1307 rtc;

void setup() {
  Serial.begin(115200);

  // Inicializar la comunicación I2C
  Wire.begin();

  // Inicializar el RTC
  if (!rtc.begin()) {
    Serial.println("No se pudo encontrar el RTC");
    while (1);
  }

  if (!rtc.isrunning()) {
    Serial.println("El RTC no está corriendo, estableciendo la fecha y hora...");

    // Establecer la fecha y hora (Año, Mes, Día, Hora, Minuto, Segundo)
    rtc.adjust(DateTime(F(__DATE__), F(__TIME__)));
    // O establece una fecha/hora personalizada
    // rtc.adjust(DateTime(2024, 6, 14, 15, 30, 0));
  } else {
    Serial.println("El RTC ya está corriendo, no se necesita ajustar la hora.");
  }
  // Actualizar la fecha y hora cada vez que se ejecuta el código
  Serial.println("Actualizando la fecha y hora del RTC...");
  // Establecer la fecha y hora (Año, Mes, Día, Hora, Minuto, Segundo)
  rtc.adjust(DateTime(F(__DATE__), F(__TIME__)));
  // O establece una fecha/hora personalizada
  // rtc.adjust(DateTime(2024, 6, 14, 15, 30, 0));
}

void loop() {
  DateTime now = rtc.now();

  Serial.print(now.year(), DEC);
  Serial.print('/');
  Serial.print(now.month(), DEC);
  Serial.print('/');
  Serial.print(now.day(), DEC);
  Serial.print(" ");
  Serial.print(now.hour(), DEC);
  Serial.print(':');
  Serial.print(now.minute(), DEC);
  Serial.print(':');
  Serial.print(now.second(), DEC);
  Serial.println();

  delay(1000);
}