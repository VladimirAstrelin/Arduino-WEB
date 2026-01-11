// Подключаем библиотеки
#include <Arduino.h>         // Основная библиотека Arduino
#include <Wire.h>            // Для работы с I2C (дисплей подключен по I2C)
#include <Adafruit_GFX.h>    // Графическая библиотека для дисплеев
#include <Adafruit_SSD1306.h> // Библиотека для дисплея SSD1306

// ===== НАСТРОЙКИ ДИСПЛЕЯ =====
#define SCREEN_WIDTH 128     // Ширина дисплея в пикселях
#define SCREEN_HEIGHT 64     // Высота дисплея в пикселях
#define OLED_RESET -1        // Пин сброса (-1 означает не используется)
#define SCREEN_ADDRESS 0x3C  // Адрес дисплея на шине I2C

// Создаем объект дисплея
Adafruit_SSD1306 display(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, OLED_RESET);

// ===== ПИНЫ =====
const uint8_t BTN1 = 2;   // Кнопка 1 подключена к пину D2
const uint8_t BTN2 = 3;   // Кнопка 2 подключена к пину D3
const uint8_t BTN3 = 4;   // Кнопка 3 подключена к пину D4
const uint8_t LED_PIN = 13; // Светодиод на пине D13 (встроенный)

// ===== ПЕРЕМЕННЫЕ ДЛЯ КНОПОК =====
bool lastBtn1 = HIGH;           // Предыдущее состояние кнопки 1
bool lastBtn2 = HIGH;           // Предыдущее состояние кнопки 2
bool lastBtn3 = HIGH;           // Предыдущее состояние кнопки 3
unsigned long lastBtn1Time = 0; // Время последнего нажатия кнопки 1
unsigned long lastBtn2Time = 0; // Время последнего нажатия кнопки 2
unsigned long lastBtn3Time = 0; // Время последнего нажатия кнопки 3
const unsigned long debounceDelay = 50; // Задержка для устранения "дребезга" (мс)

// ===== ПЕРЕМЕННЫЕ ДЛЯ СВЕТОДИОДА =====
String ledMode = "OFF";           // Текущий режим светодиода
unsigned long lastBlinkTime = 0;  // Время последнего мигания
unsigned long blinkInterval = 500; // Интервал мигания (мс)
unsigned long lastFadeTime = 0;   // Время последнего изменения яркости
const unsigned long fadeInterval = 30; // Интервал изменения яркости (мс)
int fadeValue = 0;                // Текущая яркость (0-255)
int fadeDirection = 5;            // Направление изменения яркости (+ или -)
int blinkFrequency = 5;           // Частота мигания (1-10)

// ===== БУФЕР ДЛЯ ПРИЁМА =====
String inputBuffer = ""; // Буфер для накопления данных из Serial

// ===== ФУНКЦИЯ ОТОБРАЖЕНИЯ ТЕКСТА =====
void displayText(String text) {
    display.clearDisplay();      // Очищаем дисплей
    display.setTextSize(1);      // Устанавливаем размер текста (1 = маленький)
    display.setTextColor(SSD1306_WHITE); // Белый текст
    display.setCursor(0, 0);     // Устанавливаем курсор в левый верхний угол
    display.println(text);       // Выводим текст
    display.display();           // Показываем на дисплее
}

// ===== ОБНОВЛЕНИЕ ИНТЕРВАЛА МИГАНИЯ =====
void updateBlinkInterval() {
    // Преобразуем частоту 1-10 в интервал 1900-100 мс
    // Чем больше частота, тем меньше интервал (быстрее мигает)
    blinkInterval = 2100 - (blinkFrequency * 200);
}

// ===== УПРАВЛЕНИЕ СВЕТОДИОДОМ =====
void setLedMode(String mode) {
    ledMode = mode; // Сохраняем новый режим
    
    if (mode == "OFF") {
        digitalWrite(LED_PIN, LOW);   // Выключаем светодиод
        Serial.println("LED_OFF_OK"); // Отправляем подтверждение
    } 
    else if (mode == "ON") {
        digitalWrite(LED_PIN, HIGH);  // Включаем светодиод
        Serial.println("LED_ON_OK");  // Отправляем подтверждение
    }
    else if (mode == "BLINK") {
        lastBlinkTime = millis();     // Запоминаем время
        digitalWrite(LED_PIN, HIGH);  // Включаем светодиод
        updateBlinkInterval();        // Обновляем интервал мигания
        Serial.println("LED_BLINK_OK"); // Отправляем подтверждение
    }
    else if (mode == "FADE") {
        fadeValue = 0;                // Начинаем с минимальной яркости
        fadeDirection = 5;            // Будем увеличивать яркость
        analogWrite(LED_PIN, fadeValue); // Устанавливаем яркость (ШИМ)
        Serial.println("LED_FADE_OK"); // Отправляем подтверждение
    }
}

// ===== ЭФФЕКТЫ СВЕТОДИОДА =====
void updateLedEffects() {
    unsigned long currentMillis = millis(); // Текущее время
    
    if (ledMode == "BLINK") {
        // Режим мигания
        if (currentMillis - lastBlinkTime >= blinkInterval) {
            // Если прошло достаточно времени
            digitalWrite(LED_PIN, !digitalRead(LED_PIN)); // Меняем состояние
            lastBlinkTime = currentMillis; // Обновляем время
        }
    }
    else if (ledMode == "FADE") {
        // Режим "дыхания"
        if (currentMillis - lastFadeTime >= fadeInterval) {
            fadeValue += fadeDirection; // Изменяем яркость
            
            // Если достигли минимума - начинаем увеличивать
            if (fadeValue <= 0) {
                fadeValue = 0;
                fadeDirection = 5; // Теперь увеличиваем
            } 
            // Если достигли максимума - начинаем уменьшать
            else if (fadeValue >= 255) {
                fadeValue = 255;
                fadeDirection = -5; // Теперь уменьшаем
            }
            
            analogWrite(LED_PIN, fadeValue); // Устанавливаем новую яркость
            lastFadeTime = currentMillis;    // Обновляем время
        }
    }
}

// ===== SETUP (выполняется один раз при запуске) =====
void setup() {
    // Настраиваем пины
    pinMode(BTN1, INPUT_PULLUP);  // Кнопка 1 с подтяжкой к питанию
    pinMode(BTN2, INPUT_PULLUP);  // Кнопка 2 с подтяжкой к питанию
    pinMode(BTN3, INPUT_PULLUP);  // Кнопка 3 с подтяжкой к питанию
    pinMode(LED_PIN, OUTPUT);     // Светодиод как выход
    digitalWrite(LED_PIN, LOW);   // Выключаем светодиод
    
    // Настраиваем Serial связь
    Serial.begin(115200);  // Скорость 115200 бит/с
    delay(1000);           // Ждем секунду для стабилизации
    
    // Инициализация дисплея
    if (display.begin(SSD1306_SWITCHCAPVCC, SCREEN_ADDRESS)) {
        // Если дисплей инициализирован успешно
        display.clearDisplay();  // Очищаем
        display.setTextSize(2);  // Большой текст
        display.setTextColor(SSD1306_WHITE); // Белый цвет
        display.setCursor(0, 0); // В левый верхний угол
        display.println("Arduino"); // Пишем "Arduino"
        display.println("Ready!");  // Пишем "Ready!"
        display.display();  // Показываем
        delay(2000);        // Ждем 2 секунды
        display.clearDisplay(); // Очищаем
        display.display();  // Показываем пустой экран
    }
    
    Serial.println("ARDUINO_READY"); // Сообщаем, что готовы
    inputBuffer.reserve(500);        // Резервируем память для буфера
}

// ===== LOOP (выполняется постоянно) =====
void loop() {
    // ===== ЧИТАЕМ SERIAL (данные с компьютера) =====
    while (Serial.available() > 0) {
        char c = Serial.read(); // Читаем один символ
        
        if (c == '\n') {
            // Если получили символ новой строки - команда завершена
            if (inputBuffer.length() > 0) {
                String cmd = inputBuffer; // Копируем команду
                cmd.trim(); // Убираем пробелы по краям
                
                // DISPLAY команда (отправка текста на дисплей)
                if (cmd.startsWith("DISPLAY:")) {
                    String text = cmd.substring(8); // Берем текст после "DISPLAY:"
                    text.trim(); // Убираем пробелы
                    displayText(text); // Выводим текст на дисплей
                    Serial.println("DISPLAY_OK"); // Отправляем подтверждение
                }
                // LED команды (управление светодиодом)
                else if (cmd.startsWith("LED:")) {
                    String ledCmd = cmd.substring(4); // Берем команду после "LED:"
                    ledCmd.trim(); // Убираем пробелы
                    
                    // Включить светодиод
                    if (ledCmd == "ON") {
                        setLedMode("ON");
                    }
                    // Выключить светодиод
                    else if (ledCmd == "OFF") {
                        setLedMode("OFF");
                    }
                    // Режим мигания
                    else if (ledCmd == "BLINK") {
                        setLedMode("BLINK");
                    }
                    // Режим "дыхания"
                    else if (ledCmd == "FADE") {
                        setLedMode("FADE");
                    }
                    // Установка частоты мигания
                    else if (ledCmd.startsWith("FREQ:")) {
                        int freq = ledCmd.substring(5).toInt(); // Преобразуем в число
                        if (freq >= 1 && freq <= 10) {
                            blinkFrequency = freq; // Сохраняем частоту
                            updateBlinkInterval(); // Обновляем интервал
                            Serial.println("LED_FREQ_OK"); // Подтверждение
                        }
                    }
                }
                
                inputBuffer = ""; // Очищаем буфер для следующей команды
            }
        }
        else if (c != '\r') {
            // Если не символ возврата каретки - добавляем в буфер
            inputBuffer += c;
            // Защита от переполнения
            if (inputBuffer.length() > 500) {
                inputBuffer = ""; // Если слишком много - очищаем
            }
        }
    }
    
    // ===== ЭФФЕКТЫ СВЕТОДИОДА =====
    updateLedEffects(); // Обновляем состояние светодиода
    
    // ===== КНОПКИ =====
    unsigned long currentMillis = millis(); // Текущее время
    
    // Кнопка 1
    bool btn1 = digitalRead(BTN1); // Читаем состояние
    if (btn1 == LOW && lastBtn1 == HIGH && (currentMillis - lastBtn1Time > debounceDelay)) {
        // Если кнопка нажата (LOW), была отпущена и прошло достаточно времени
        Serial.println("BTN1_PRESSED"); // Отправляем сообщение
        displayText("BTN 1"); // Показываем на дисплее
        lastBtn1Time = currentMillis; // Запоминаем время нажатия
    }
    lastBtn1 = btn1; // Сохраняем состояние для следующего цикла
    
    // Кнопка 2
    bool btn2 = digitalRead(BTN2);
    if (btn2 == LOW && lastBtn2 == HIGH && (currentMillis - lastBtn2Time > debounceDelay)) {
        Serial.println("BTN2_PRESSED");
        displayText("BTN 2");
        lastBtn2Time = currentMillis;
    }
    lastBtn2 = btn2;
    
    // Кнопка 3
    bool btn3 = digitalRead(BTN3);
    if (btn3 == LOW && lastBtn3 == HIGH && (currentMillis - lastBtn3Time > debounceDelay)) {
        Serial.println("BTN3_PRESSED");
        displayText("BTN 3");
        lastBtn3Time = currentMillis;
    }
    lastBtn3 = btn3;
    
    delay(10); // Небольшая задержка для стабильности
}