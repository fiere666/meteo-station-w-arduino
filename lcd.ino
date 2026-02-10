#include <LiquidCrystal.h>
#include "DHT.h"
#include <ThreeWire.h>
#include <RtcDS1302.h>

// ========== НАСТРОЙКА ПИНОВ ==========
// LCD (16x2) - подключается к 12, 11, 5, 4, 3, 2
LiquidCrystal lcd(12, 11, 5, 4, 3, 2);

// DHT11 - подключается к пину 9
DHT dht(9, DHT11);

// RTC DS1302 - подключается: DAT→6, CLK→7, RST→8
ThreeWire myWire(6, 7, 8);
RtcDS1302<ThreeWire> rtc(myWire);

// Датчик воды - подключается к аналоговому пину A0
#define WATER_SENSOR_PIN A0

// ========== НАСТРОЙКИ ДАТЧИКА ВОДЫ ==========
// Калибровочные значения (подстройте под свой датчик!)
const int DRY_VALUE = 1023;     // Значение в воздухе (сухо)
const int WET_VALUE = 200;     // Значение в воде (мокро)
// Примечание: чем больше значение - тем суше!

// Пороги для определения уровня воды
const int WATER_LEVEL_1 = 200; // Очень мало воды
const int WATER_LEVEL_2 = 400; // Мало воды
const int WATER_LEVEL_3 = 600; // Средний уровень
const int WATER_LEVEL_4 = 800; // Много воды

// ========== ПЕРЕМЕННЫЕ ==========
float humidity, temperature;
int waterSensorValue = 0;
int waterPercent = 0;
String waterStatus = "";
unsigned long lastUpdate = 0;
const long interval = 2000;

// ========== УСТАНОВКА ВРЕМЕНИ (ОДИН РАЗ!) ==========
// РАСКОММЕНТИРУЙТЕ ЭТИ 3 СТРОКИ, чтобы установить время
// После установки СНОВА ЗАКОММЕНТИРУЙТЕ!
/*
#define SET_TIME_NOW  // Удалите "//" в начале этой строки
const int setYear = 2026;
const int setMonth = 02;
const int setDay = 9;
const int setHour = 16;
const int setMinute = 01;
const int setSecond = 0;
*/

void setup() {
  Serial.begin(9600);
  
  // Инициализация LCD
  lcd.begin(16, 2);
  lcd.print("Meteo Station");
  lcd.setCursor(0, 1);
  lcd.print("With Water Sensor");
  delay(2000);
  
  // Инициализация DHT
  dht.begin();
  
  // Инициализация датчика воды
  pinMode(WATER_SENSOR_PIN, INPUT);
  
  // Инициализация RTC
  rtc.Begin();
  
  // ========== ПРОВЕРКА И УСТАНОВКА ВРЕМЕНИ ==========
  #ifdef SET_TIME_NOW
    // Установка времени (выполнится только если раскомментировали SET_TIME_NOW)
    lcd.clear();
    lcd.print("Setting time...");
    
    RtcDateTime newTime = RtcDateTime(setYear, setMonth, setDay, 
                                      setHour, setMinute, setSecond);
    
    if (newTime.IsValid()) {
      rtc.SetDateTime(newTime);
      lcd.setCursor(0, 1);
      lcd.print("Time SET!");
      Serial.println("========== TIME SET ==========");
      Serial.print("New time: ");
      printDateTimeToSerial(newTime);
    } else {
      lcd.setCursor(0, 1);
      lcd.print("Invalid time!");
    }
    delay(3000);
  #endif
  
  // Проверка времени RTC
  RtcDateTime now = rtc.GetDateTime();
  
  if (!now.IsValid()) {
    lcd.clear();
    lcd.print("RTC ERROR!");
    lcd.setCursor(0, 1);
    lcd.print("Check battery");
    while(1); // Остановка
  }
  
  // Проверка, не слишком ли старое время (до 2000 года)
  if (now.Year() < 2020) {
    lcd.clear();
    lcd.print("Old time detected");
    lcd.setCursor(0, 1);
    lcd.print("Need to set time");
    delay(3000);
  }
  
  lcd.clear();
  
  // Создаем специальные символы для графиков
  createCustomChars();
}

// ========== СОЗДАНИЕ СПЕЦИАЛЬНЫХ СИМВОЛОВ ==========
void createCustomChars() {
  // Создаем 8 специальных символов для графиков
  byte fullBlock[8] = {0b11111, 0b11111, 0b11111, 0b11111, 0b11111, 0b11111, 0b11111, 0b11111};
  byte bar1[8] = {0b10000, 0b10000, 0b10000, 0b10000, 0b10000, 0b10000, 0b10000, 0b10000};
  byte bar2[8] = {0b11000, 0b11000, 0b11000, 0b11000, 0b11000, 0b11000, 0b11000, 0b11000};
  byte bar3[8] = {0b11100, 0b11100, 0b11100, 0b11100, 0b11100, 0b11100, 0b11100, 0b11100};
  byte bar4[8] = {0b11110, 0b11110, 0b11110, 0b11110, 0b11110, 0b11110, 0b11110, 0b11110};
  byte bar5[8] = {0b11111, 0b11111, 0b11111, 0b11111, 0b11111, 0b11111, 0b11111, 0b11111};
  
  lcd.createChar(0, fullBlock);  // Полный блок
  lcd.createChar(1, bar1);       // 1/5 блока
  lcd.createChar(2, bar2);       // 2/5 блока
  lcd.createChar(3, bar3);       // 3/5 блока
  lcd.createChar(4, bar4);       // 4/5 блока
  lcd.createChar(5, bar5);       // 5/5 блока
}

void loop() {
  if (millis() - lastUpdate >= interval) {
    lastUpdate = millis();
    
    // Чтение данных со всех датчиков
    readAllSensors();
    
    // Проверка ошибок DHT
    if (isnan(humidity) || isnan(temperature)) {
      displayError("DHT Error!");
      return;
    }
    
    // Получение текущего времени
    RtcDateTime now = rtc.GetDateTime();
    
    // Отображение на LCD
    displayData(now);
    
    // Отладка в Serial
    debugSerial(now);
  }
}

// ========== ЧТЕНИЕ ВСЕХ ДАТЧИКОВ ==========
void readAllSensors() {
  // Чтение температуры и влажности воздуха
  humidity = dht.readHumidity();
  temperature = dht.readTemperature();
  
  // Чтение датчика воды
  waterSensorValue = analogRead(WATER_SENSOR_PIN);
  
  // Конвертация в проценты (инвертируем, так как больше значение = суше)
  waterPercent = map(waterSensorValue, DRY_VALUE, WET_VALUE, 0, 100);
  waterPercent = constrain(waterPercent, 0, 100);
  waterPercent = 100 - waterPercent; // Инвертируем: 0% = сухо, 100% = мокро
  
  // Определение статуса воды
  if (waterSensorValue > WATER_LEVEL_1) {
    waterStatus = "DRY";
  } else if (waterSensorValue > WATER_LEVEL_2) {
    waterStatus = "LOW";
  } else if (waterSensorValue > WATER_LEVEL_3) {
    waterStatus = "MED";
  } else if (waterSensorValue > WATER_LEVEL_4) {
    waterStatus = "HIGH";
  } else {
    waterStatus = "FULL";
  }
}

// ========== ФУНКЦИЯ ОТОБРАЖЕНИЯ НА LCD ==========
void displayData(RtcDateTime now) {
  static byte displayMode = 0;
  static unsigned long modeChange = 0;
  
  // Переключение режимов каждые 4 секунды
  if (millis() - modeChange > 4000) {
    modeChange = millis();
    displayMode = (displayMode + 1) % 4;
  }
  
  lcd.clear();
  
  // Первая строка: Время
  lcd.setCursor(0, 0);
  lcd.print("Time: ");
  printTwoDigitsLCD(now.Hour());
  lcd.print(":");
  printTwoDigitsLCD(now.Minute());
  lcd.print(":");
  printTwoDigitsLCD(now.Second());
  
  // Вторая строка: Переменная информация
  lcd.setCursor(0, 1);
  
  switch (displayMode) {
    case 0: // Дата
      lcd.print("Date: ");
      printTwoDigitsLCD(now.Day());
      lcd.print("/");
      printTwoDigitsLCD(now.Month());
      lcd.print("/");
      lcd.print(now.Year());
      break;
      
    case 1: // Температура и влажность воздуха
      lcd.print("T:");
      lcd.print(temperature, 1);
      lcd.print((char)223);
      lcd.print("C H:");
      lcd.print(humidity, 0);
      lcd.print("%");
      break;
      
    case 2: // Уровень воды (цифры)
      lcd.print("Water: ");
      lcd.print(waterPercent);
      lcd.print("% ");
      lcd.print(waterStatus);
      break;
      
    case 3: // Уровень воды (график)
      displayWaterGraph();
      break;
  }
}

// ========== ОТОБРАЖЕНИЕ ГРАФИКА УРОВНЯ ВОДЫ ==========
void displayWaterGraph() {
  lcd.setCursor(0, 1);
  lcd.print("W:[");
  
  // График из 10 сегментов
  int bars = map(waterPercent, 0, 100, 0, 10);
  
  // Отображаем заполненные сегменты
  for (int i = 0; i < 10; i++) {
    if (i < bars) {
      lcd.write(byte(0)); // Полный блок
    } else {
      lcd.print(" ");
    }
  }
  
  lcd.print("] ");
  lcd.print(waterPercent);
  lcd.print("%");
}

// ========== ФУНКЦИЯ ОТЛАДКИ В SERIAL ==========
void debugSerial(RtcDateTime now) {
  Serial.print("Date: ");
  printTwoDigitsSerial(now.Day());
  Serial.print("/");
  printTwoDigitsSerial(now.Month());
  Serial.print("/");
  Serial.print(now.Year());
  
  Serial.print("  Time: ");
  printTwoDigitsSerial(now.Hour());
  Serial.print(":");
  printTwoDigitsSerial(now.Minute());
  Serial.print(":");
  printTwoDigitsSerial(now.Second());
  
  Serial.print("  Temp: ");
  Serial.print(temperature, 1);
  Serial.print("C  Hum: ");
  Serial.print(humidity, 0);
  Serial.print("%");
  
  Serial.print("  Water: ");
  Serial.print(waterSensorValue);
  Serial.print(" (");
  Serial.print(waterPercent);
  Serial.print("%) ");
  Serial.println(waterStatus);
}

void printDateTimeToSerial(RtcDateTime dt) {
  Serial.print(dt.Year()); Serial.print("-");
  printTwoDigitsSerial(dt.Month()); Serial.print("-");
  printTwoDigitsSerial(dt.Day()); Serial.print(" ");
  printTwoDigitsSerial(dt.Hour()); Serial.print(":");
  printTwoDigitsSerial(dt.Minute()); Serial.print(":");
  printTwoDigitsSerial(dt.Second());
  Serial.println();
}

// ========== ВСПОМОГАТЕЛЬНЫЕ ФУНКЦИИ ==========
void displayError(const char* msg) {
  lcd.clear();
  lcd.print(msg);
  Serial.print("ERROR: ");
  Serial.println(msg);
}

void printTwoDigitsLCD(int number) {
  if (number < 10) lcd.print("0");
  lcd.print(number);
}

void printTwoDigitsSerial(int number) {
  if (number < 10) Serial.print("0");
  Serial.print(number);
}

// ========== ФУНКЦИЯ ДЛЯ КАЛИБРОВКИ ДАТЧИКА ВОДЫ ==========
void calibrateWaterSensor() {
  // Раскомментируйте эту строку в setup() для калибровки:
  // calibrateWaterSensor();
  
  lcd.clear();
  lcd.print("Calibration Mode");
  lcd.setCursor(0, 1);
  lcd.print("Sensor in AIR");
  delay(3000);
  
  // Измерение в воздухе
  int dryValue = analogRead(WATER_SENSOR_PIN);
  lcd.clear();
  lcd.print("Dry (air): ");
  lcd.print(dryValue);
  delay(3000);
  
  lcd.clear();
  lcd.print("Put sensor in");
  lcd.setCursor(0, 1);
  lcd.print("WATER now...");
  delay(5000);
  
  // Измерение в воде
  int wetValue = analogRead(WATER_SENSOR_PIN);
  lcd.clear();
  lcd.print("Wet (water): ");
  lcd.print(wetValue);
  delay(3000);
  
  lcd.clear();
  lcd.print("Calibration done!");
  lcd.setCursor(0, 1);
  lcd.print("Dry:");
  lcd.print(dryValue);
  lcd.print(" Wet:");
  lcd.print(wetValue);
  
  Serial.println("=== CALIBRATION RESULTS ===");
  Serial.print("DRY_VALUE (air): ");
  Serial.println(dryValue);
  Serial.print("WET_VALUE (water): ");
  Serial.println(wetValue);
  Serial.println("Update these values in code!");
  
  while(1); // Остановка после калибровки
}
