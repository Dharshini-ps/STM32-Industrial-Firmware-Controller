#include <Arduino.h>
#include <STM32FreeRTOS.h>
#include <queue.h>

// ======================================
// PIN CONFIGURATION
// ======================================

// Analog inputs
#define TEMP_SENSOR       A0
#define VIB_SENSOR        A1

// Status LEDs
#define GREEN_LED         D11
#define YELLOW_LED        D10
#define RED_LED           D9

// Alarm
#define BUZZER_PIN        D7

// Push buttons
#define SENSOR_FAULT_BTN  D2
#define TASK_FAULT_BTN    D3
#define RESET_BTN         D4

// ======================================
// SYSTEM THRESHOLDS
// ======================================

#define TEMP_WARNING      70
#define TEMP_CRITICAL     85

#define VIB_WARNING       70
#define VIB_CRITICAL      85

#define SENSOR_PERIOD_MS  100
#define HEALTH_TIMEOUT_MS 600
// ======================================
// SENSOR FILTER CONFIGURATION
// ======================================

#define FILTER_SIZE 5

typedef struct
{
  int samples[FILTER_SIZE];
  int index;
  int count;
  unsigned long sum;
} FilterState_t;
// ======================================
// SYSTEM DATA
// ======================================

typedef struct
{
  int temperatureRaw;
  int vibrationRaw;

  int temperaturePercent;
  int vibrationPercent;

  bool sensorFault;

} SensorData_t;

enum SystemState
{
  NORMAL,
  WARNING,
  FAULT
};

QueueHandle_t sensorQueue;

volatile TickType_t lastSensorHeartbeat = 0;

volatile bool taskFaultInjected = false;
volatile bool taskFaultDetected = false;
volatile bool resetRequested = false;
// ======================================
// MOVING AVERAGE FILTER
// ======================================

int readFilteredADC(uint8_t pin, FilterState_t *filter)
{
  int newSample = analogRead(pin);

  // Remove the oldest sample when the buffer is full.
  if (filter->count == FILTER_SIZE)
  {
    filter->sum -= filter->samples[filter->index];
  }
  else
  {
    filter->count++;
  }

  // Store the new sample.
  filter->samples[filter->index] = newSample;
  filter->sum += newSample;

  // Move to the next buffer position.
  filter->index = (filter->index + 1) % FILTER_SIZE;

  // Return the average of available samples.
  return filter->sum / filter->count;
}
// ======================================
// SENSOR TASK
// ======================================

void SensorTask(void *parameter)
{
  SensorData_t data;

  // Separate filters for the two sensor inputs.
  FilterState_t temperatureFilter = {};
  FilterState_t vibrationFilter = {};

  for (;;)
  {
    // Read filtered ADC values.
    data.temperatureRaw =
      readFilteredADC(TEMP_SENSOR, &temperatureFilter);

    data.vibrationRaw =
      readFilteredADC(VIB_SENSOR, &vibrationFilter);
    data.temperaturePercent =
      map(data.temperatureRaw, 0, 4095, 0, 100);

    data.vibrationPercent =
      map(data.vibrationRaw, 0, 4095, 0, 100);

    data.sensorFault =
      (digitalRead(SENSOR_FAULT_BTN) == LOW);

    // Simulate a sensor task failure.
    taskFaultInjected =
      (digitalRead(TASK_FAULT_BTN) == LOW);

    if (digitalRead(RESET_BTN) == LOW)
    {
      resetRequested = true;
    }

    // Update heartbeat only after successful work.
    if (!taskFaultInjected)
    {
      lastSensorHeartbeat = xTaskGetTickCount();
    }

    // Send latest sensor data to control task.
    xQueueOverwrite(sensorQueue, &data);

    vTaskDelay(pdMS_TO_TICKS(SENSOR_PERIOD_MS));
  }
}

// ======================================
// HEALTH MONITOR TASK
// ======================================

void HealthTask(void *parameter)
{
  for (;;)
  {
    TickType_t now = xTaskGetTickCount();

    TickType_t elapsed = now - lastSensorHeartbeat;

    if (taskFaultInjected ||
        elapsed > pdMS_TO_TICKS(HEALTH_TIMEOUT_MS))
    {
      taskFaultDetected = true;
    }

    vTaskDelay(pdMS_TO_TICKS(100));
  }
}

// ======================================
// CONTROL TASK
// ======================================

void ControlTask(void *parameter)
{
  SensorData_t data;

  SystemState currentState = NORMAL;
  SystemState previousState = NORMAL;

  int faultCode = 0;

  TickType_t lastPrint = 0;

  for (;;)
  {
    if (xQueueReceive(sensorQueue, &data,
                      pdMS_TO_TICKS(100)) == pdPASS)
    {
      bool safeCondition =
        data.temperaturePercent < TEMP_WARNING &&
        data.vibrationPercent < VIB_WARNING &&
        !data.sensorFault &&
        !taskFaultInjected;

      // Recovery request.
      if (resetRequested && safeCondition)
      {
        taskFaultDetected = false;
        resetRequested = false;

        Serial.println("Recovery request accepted.");
      }

      // Default state.
      currentState = NORMAL;
      faultCode = 0;

      // Fault priority.
      if (data.sensorFault)
      {
        currentState = FAULT;
        faultCode = 1;
      }
      else if (taskFaultDetected)
      {
        currentState = FAULT;
        faultCode = 3;
      }
      else if (data.temperaturePercent >= TEMP_CRITICAL)
      {
        currentState = FAULT;
        faultCode = 4;
      }
      else if (data.vibrationPercent >= VIB_CRITICAL)
      {
        currentState = FAULT;
        faultCode = 5;
      }
      // Warning conditions.
      else if (data.temperaturePercent >= TEMP_WARNING ||
               data.vibrationPercent >= VIB_WARNING)
      {
        currentState = WARNING;
      }

      // Output control.
      if (currentState == NORMAL)
      {
        digitalWrite(GREEN_LED, HIGH);
        digitalWrite(YELLOW_LED, LOW);
        digitalWrite(RED_LED, LOW);

        noTone(BUZZER_PIN);
      }
      else if (currentState == WARNING)
      {
        digitalWrite(GREEN_LED, LOW);
        digitalWrite(YELLOW_LED, HIGH);
        digitalWrite(RED_LED, LOW);

        noTone(BUZZER_PIN);
      }
      else
      {
        digitalWrite(GREEN_LED, LOW);
        digitalWrite(YELLOW_LED, LOW);
        digitalWrite(RED_LED, HIGH);

        tone(BUZZER_PIN, 2000);
      }

      // Print state changes.
      if (currentState != previousState)
      {
        Serial.println();
        Serial.println("SYSTEM STATE CHANGED");

        if (currentState == NORMAL)
          Serial.println("STATE: NORMAL");
        else if (currentState == WARNING)
          Serial.println("STATE: WARNING");
        else
        {
          Serial.print("STATE: FAULT, CODE: F00");
          Serial.println(faultCode);
        }

        previousState = currentState;
      }

      // Periodic diagnostics.
      if (millis() - lastPrint >= 1000)
      {
        lastPrint = millis();

        Serial.print("Temperature: ");
        Serial.print(data.temperaturePercent);
        Serial.println("%");

        Serial.print("Vibration: ");
        Serial.print(data.vibrationPercent);
        Serial.println("%");

        Serial.print("Sensor ADC: ");
        Serial.print(data.temperatureRaw);
        Serial.print(", ");
        Serial.println(data.vibrationRaw);

        Serial.println("----------------------");
      }
    }
  }
}

// ======================================
// SETUP
// ======================================

void setup()
{
  Serial.begin(115200);

  analogReadResolution(12);

  // Sensor inputs.
  pinMode(TEMP_SENSOR, INPUT);
  pinMode(VIB_SENSOR, INPUT);

  // Buttons.
  pinMode(SENSOR_FAULT_BTN, INPUT_PULLUP);
  pinMode(TASK_FAULT_BTN, INPUT_PULLUP);
  pinMode(RESET_BTN, INPUT_PULLUP);

  // Outputs.
  pinMode(GREEN_LED, OUTPUT);
  pinMode(YELLOW_LED, OUTPUT);
  pinMode(RED_LED, OUTPUT);
  pinMode(BUZZER_PIN, OUTPUT);

  digitalWrite(GREEN_LED, LOW);
  digitalWrite(YELLOW_LED, LOW);
  digitalWrite(RED_LED, LOW);

  noTone(BUZZER_PIN);

  Serial.println();
  Serial.println("================================");
  Serial.println("STM32 INDUSTRIAL CONTROLLER");
  Serial.println("FreeRTOS Monitoring System");
  Serial.println("================================");

  // Create one-item sensor mailbox.
  sensorQueue = xQueueCreate(1, sizeof(SensorData_t));

  if (sensorQueue == NULL)
  {
    Serial.println("ERROR: Queue creation failed!");
    while (1);
  }

  lastSensorHeartbeat = xTaskGetTickCount();

  // Create FreeRTOS tasks.
  xTaskCreate(
    SensorTask,
    "Sensor",
    256,
    NULL,
    2,
    NULL
  );

  xTaskCreate(
    ControlTask,
    "Control",
    384,
    NULL,
    3,
    NULL
  );

  xTaskCreate(
    HealthTask,
    "Health",
    256,
    NULL,
    2,
    NULL
  );

  Serial.println("All tasks created.");
  Serial.println("Starting scheduler...");

  vTaskStartScheduler();

  // Normally never reached.
  while (1);
}

void loop()
{
  // FreeRTOS manages the application tasks.
}