// Подключаем библиотеки
#include <Arduino.h>         // Основная библиотека Arduino
#include <Wire.h>            // Для работы с I2C (дисплей подключен по I2C)
#include <Adafruit_GFX.h>    // Графическая библиотека для дисплеев
#include <Adafruit_SSD1306.h> // Библиотека для дисплея SSD1306

// ===== НАСТРОЙКИ ДИСПЛЕЯ =====
#define SCREEN_WIDTH 128     // Ширина дисплея в пикселях
#define SCREEN_HEIGHT 32     // Высота дисплея в пикселях (изменено с 64 на 32)
#define OLED_RESET -1        // Пин сброса (-1 означает не используется)
#define SCREEN_ADDRESS 0x3C  // Адрес дисплея на шине I2C

// Создаем объект дисплея
Adafruit_SSD1306 display(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, OLED_RESET);

// ===== ПИНЫ =====
const uint8_t BTN1 = 2;      // Кнопка подключена к пину D2
const uint8_t LED_PIN = 13;  // Светодиод на пине D13 (встроенный)
const uint8_t POT_PIN = A0;  // Потенциометр подключен к A0

// ===== ПЕРЕМЕННЫЕ ДЛЯ КНОПОК =====
bool lastBtn1 = HIGH;           // Предыдущее состояние кнопки
unsigned long lastBtn1Time = 0; // Время последнего нажатия кнопки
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

// ===== ПЕРЕМЕННЫЕ ДЛЯ ПОТЕНЦИОМЕТРА =====
unsigned long lastPotReadTime = 0;  // Время последнего считывания потенциометра
const unsigned long potReadInterval = 100; // Интервал считывания (100 мс)
int lastPotValue = -1;  // Последнее значение потенциометра
const int potThreshold = 5; // Порог изменения для отправки данных

// ===== ПЕРЕМЕННЫЕ ДЛЯ ДИСПЛЕЯ =====
enum DisplayMode {
    MODE_TEXT,        // Режим отображения текста
    MODE_POTENTIOMETER // Режим отображения потенциометра
};

DisplayMode currentDisplayMode = MODE_POTENTIOMETER; // По умолчанию показываем потенциометр
String displayTextBuffer = ""; // Буфер для текста
unsigned long displayTextTime = 0; // Время отображения текста
const unsigned long displayTextDuration = 5000; // Длительность отображения текста (5 сек)

// ===== БУФЕР ДЛЯ ПРИЁМА =====
String inputBuffer = ""; // Буфер для накопления данных из Serial

// ===== ФУНКЦИЯ ОТОБРАЖЕНИЯ ТЕКСТА =====
void displayText(String text) {
    display.clearDisplay();      // Очищаем дисплей
    display.setTextSize(1);      // Устанавливаем размер текста (1 = маленький)
    display.setTextColor(SSD1306_WHITE); // Белый текст
    display.setCursor(0, 0);     // Устанавливаем курсор в левый верхний угол
    
    // Для дисплея 128x32 с размером текста 1:
    // - Ширина символа: ~6 пикселей
    // - На строку помещается: ~21 символ
    // - Высота строки: 8 пикселей
    // - Всего строк: 4
    
    // Разбиваем текст на строки по 21 символу
    int maxCharsPerLine = 21;
    int currentY = 0;
    int lineHeight = 8;
    int maxLines = 4; // Для дисплея 32 пикселя
    int linesDrawn = 0;
    
    int textLength = text.length();
    int startPos = 0;
    
    while (startPos < textLength && linesDrawn < maxLines) {
        // Определяем сколько символов взять для этой строки
        int charsToTake = min(maxCharsPerLine, textLength - startPos);
        String line = text.substring(startPos, startPos + charsToTake);
        
        // Выводим строку
        display.setCursor(0, currentY);
        display.print(line);
        
        // Переходим к следующей строке
        startPos += charsToTake;
        currentY += lineHeight;
        linesDrawn++;
    }
    
    display.display();           // Показываем на дисплее
}

// ===== ФУНКЦИЯ ОТОБРАЖЕНИЯ ПОТЕНЦИОМЕТРА =====
void displayPotentiometer(int rawValue, float voltage) {
    display.clearDisplay();
    display.setTextSize(1);
    display.setTextColor(SSD1306_WHITE);
    
    // Первая строка: RAW значение
    display.setCursor(0, 0);
    display.print("RAW: ");
    display.print(rawValue);
    display.println(" / 1023");
    
    // Вторая строка: Напряжение
    display.setCursor(0, 12);
    display.print("Voltage: ");
    display.print(voltage, 2);
    display.println(" V");
    
    // Третья строка: визуальная шкала
    display.setCursor(0, 24);
    int barWidth = map(rawValue, 0, 1023, 0, 126);
    display.drawRect(0, 24, 128, 8, SSD1306_WHITE);
    display.fillRect(1, 25, barWidth, 6, SSD1306_WHITE);
    
    display.display();
}

// ===== ОБНОВЛЕНИЕ ИНТЕРВАЛА МИГАНИЯ =====
void updateBlinkInterval() {
    // Преобразуем частоту 1-10 в интервал 2000-100 мс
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
        lastFadeTime = millis();      // Сбрасываем таймер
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

// ===== ЧТЕНИЕ ПОТЕНЦИОМЕТРА =====
void readPotentiometer() {
    unsigned long currentMillis = millis();
    
    // Читаем каждые 100 мс
    if (currentMillis - lastPotReadTime >= potReadInterval) {
        lastPotReadTime = currentMillis;
        
        // Считываем значение с потенциометра
        int rawValue = analogRead(POT_PIN);
        
        // Проверяем, изменилось ли значение значительно
        if (abs(rawValue - lastPotValue) >= potThreshold) {
            lastPotValue = rawValue;
            
            // Преобразуем в напряжение (0-5V)
            float voltage = (rawValue / 1023.0) * 5.0;
            
            // Отправляем данные в Serial
            Serial.print("POT:");
            Serial.print(rawValue);
            Serial.print(":");
            Serial.println(voltage, 2);
            
            // Обновляем дисплей ТОЛЬКО если мы в режиме потенциометра
            if (currentDisplayMode == MODE_POTENTIOMETER) {
                displayPotentiometer(rawValue, voltage);
            }
        }
    }
}

// ===== ОБНОВЛЕНИЕ ДИСПЛЕЯ =====
void updateDisplay() {
    unsigned long currentMillis = millis();
    
    // Если отображается текст и прошло достаточно времени
    if (currentDisplayMode == MODE_TEXT && 
        currentMillis - displayTextTime >= displayTextDuration) {
        // Возвращаемся к отображению потенциометра
        currentDisplayMode = MODE_POTENTIOMETER;
        
        // Немедленно обновляем дисплей с текущим значением потенциометра
        int rawValue = analogRead(POT_PIN);
        float voltage = (rawValue / 1023.0) * 5.0;
        displayPotentiometer(rawValue, voltage);
    }
}

// ===== ОБРАБОТКА КОМАНД =====
void processCommand(String cmd) {
    cmd.trim(); // Убираем пробелы по краям
    
    // DISPLAY команда (отправка текста на дисплей)
    if (cmd.startsWith("DISPLAY:")) {
        String text = cmd.substring(8); // Берем текст после "DISPLAY:"
        text.trim(); // Убираем пробелы
        
        // Переключаем режим на текст
        currentDisplayMode = MODE_TEXT;
        displayTextBuffer = text;
        displayTextTime = millis();
        
        // Выводим текст
        displayText(text);
        
        // Задержка для стабильности
        delay(10);
        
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
}

// ===== SETUP (выполняется один раз при запуске) =====
void setup() {
    // Настраиваем пины
    pinMode(BTN1, INPUT_PULLUP);  // Кнопка с подтяжкой к питанию
    pinMode(LED_PIN, OUTPUT);     // Светодиод как выход
    digitalWrite(LED_PIN, LOW);   // Выключаем светодиод
    pinMode(POT_PIN, INPUT);      // Потенциометр как вход
    
    // Настраиваем Serial связь
    Serial.begin(115200);  // Скорость 115200 бит/с
    delay(1000);           // Ждем секунду для стабилизации
    
    // Инициализация дисплея
    if (display.begin(SSD1306_SWITCHCAPVCC, SCREEN_ADDRESS)) {
        // Если дисплей инициализирован успешно
        display.clearDisplay();  // Очищаем
        display.setTextSize(1);  // Размер текста 1
        display.setTextColor(SSD1306_WHITE); // Белый цвет
        display.setCursor(0, 0); // В левый верхний угол
        display.println("Arduino Nano");
        display.println("SSD1306 128x32");
        display.println("Ready!");
        display.display();  // Показываем
        delay(2000);        // Ждем 2 секунды
        
        // Начинаем показывать потенциометр
        currentDisplayMode = MODE_POTENTIOMETER;
        int rawValue = analogRead(POT_PIN);
        float voltage = (rawValue / 1023.0) * 5.0;
        displayPotentiometer(rawValue, voltage);
    } else {
        Serial.println("DISPLAY_ERROR");
    }
    
    Serial.println("ARDUINO_READY"); // Сообщаем, что готовы
    inputBuffer.reserve(200);        // Резервируем память для буфера
}

// ===== LOOP (выполняется постоянно) =====
void loop() {
    // ===== ЧИТАЕМ SERIAL (данные с компьютера) =====
    while (Serial.available() > 0) {
        char c = Serial.read(); // Читаем один символ
        
        if (c == '\n') {
            // Если получили символ новой строки - команда завершена
            if (inputBuffer.length() > 0) {
                processCommand(inputBuffer);
                inputBuffer = ""; // Очищаем буфер для следующей команды
            }
        }
        else if (c != '\r') {
            // Если не символ возврата каретки - добавляем в буфер
            inputBuffer += c;
            // Защита от переполнения
            if (inputBuffer.length() > 200) {
                inputBuffer = ""; // Если слишком много - очищаем
            }
        }
    }
    
    // ===== ЭФФЕКТЫ СВЕТОДИОДА =====
    updateLedEffects(); // Обновляем состояние светодиода
    
    // ===== ЧТЕНИЕ ПОТЕНЦИОМЕТРА =====
    readPotentiometer(); // Читаем потенциометр и отправляем данные
    
    // ===== ОБНОВЛЕНИЕ ДИСПЛЕЯ =====
    updateDisplay(); // Проверяем, не пора ли вернуться к показу потенциометра
    
    // ===== КНОПКА =====
    unsigned long currentMillis = millis(); // Текущее время
    
    // Кнопка на D2
    bool btn1 = digitalRead(BTN1); // Читаем состояние
    if (btn1 == LOW && lastBtn1 == HIGH && (currentMillis - lastBtn1Time > debounceDelay)) {
        // Переключаем режим на текст
        currentDisplayMode = MODE_TEXT;
        displayTextBuffer = "BTN D2";
        displayTextTime = currentMillis;
        
        delay(10); // Небольшая задержка
        
        Serial.println("BTN1_PRESSED"); // Отправляем сообщение
        displayText("BTN D2"); // Показываем на дисплее
        
        delay(10); // Задержка для стабильности
        
        lastBtn1Time = currentMillis; // Запоминаем время нажатия
    }
    lastBtn1 = btn1; // Сохраняем состояние для следующего цикла
    
    // Небольшая задержка для стабильности
    delay(10);
}