/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file           : main.c
  * @brief          : Main program body
  ******************************************************************************
  * @attention
  *
  * Copyright (c) 2026 STMicroelectronics.
  * All rights reserved.
  *
  * This software is licensed under terms that can be found in the LICENSE file
  * in the root directory of this software component.
  * If no LICENSE file comes with this software, it is provided AS-IS.
  *
  ******************************************************************************
  */
/* USER CODE END Header */
/* Includes ------------------------------------------------------------------*/
#include "main.h"
#include "cmsis_os.h"

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */
#include <stdio.h>
#include <string.h>
/* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN PTD */
/* The system only switches between automatic control and direct UART control. */
typedef enum
{
  AUTO_MODE = 0,
  MANUAL_MODE
} RoomMode_t;

/* Output task reduces all LED handling to a simple color selection. */
typedef enum
{
  LED_OFF = 0,
  LED_GREEN,
  LED_RED
} LedColor_t;
/* USER CODE END PTD */

/* Private define ------------------------------------------------------------*/
/* USER CODE BEGIN PD */
/* ADC input is treated as a simulated room level source. */
#define ADC_MAX_VALUE             4095U
#define ROOM_LEVEL_THRESHOLD      60U
/* Fixed PWM values keep buzzer and servo control predictable. */
#define BUZZER_PWM_COMPARE        500U
#define SERVO_MIN_PULSE_US        500U
#define SERVO_MAX_PULSE_US        2500U
#define UART_RX_BUFFER_SIZE       32U
/* USER CODE END PD */

/* Private macro -------------------------------------------------------------*/
/* USER CODE BEGIN PM */

/* USER CODE END PM */

/* Private variables ---------------------------------------------------------*/
ADC_HandleTypeDef hadc1;

TIM_HandleTypeDef htim1;

TIM_HandleTypeDef htim3;

UART_HandleTypeDef huart2;

/* Definitions for inputTask */
osThreadId_t inputTaskHandle;
const osThreadAttr_t inputTask_attributes = {
  .name = "inputTask",
  .stack_size = 128 * 4,
  .priority = (osPriority_t) osPriorityNormal,
};
/* Definitions for controlTask */
osThreadId_t controlTaskHandle;
const osThreadAttr_t controlTask_attributes = {
  .name = "controlTask",
  .stack_size = 128 * 4,
  .priority = (osPriority_t) osPriorityNormal,
};
/* Definitions for outputTask */
osThreadId_t outputTaskHandle;
const osThreadAttr_t outputTask_attributes = {
  .name = "outputTask",
  .stack_size = 256 * 4,
  .priority = (osPriority_t) osPriorityAboveNormal,
};
/* USER CODE BEGIN PV */
/* Shared state written by tasks and reflected on hardware/UART. */
static volatile RoomMode_t currentMode = AUTO_MODE;
static volatile uint32_t potRawValue = 0U;
static volatile uint8_t roomLevel = 0U;
static volatile uint8_t alarmActive = 0U;

/* These are the outputs currently applied to the board. */
static volatile LedColor_t activeLedColor = LED_GREEN;
static volatile uint8_t activeBuzzerOn = 0U;
static volatile uint16_t activeServoAngle = 0U;

/* Manual mode keeps its own output set until a UART command changes it. */
static volatile LedColor_t manualLedColor = LED_GREEN;
static volatile uint8_t manualBuzzerOn = 0U;
static volatile uint16_t manualServoAngle = 0U;

/* Output task watches this counter and prints a fresh status when it changes. */
static volatile uint32_t statusVersion = 0U;
/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
void SystemClock_Config(void);
static void MX_GPIO_Init(void);
static void MX_ADC1_Init(void);
static void MX_TIM1_Init(void);
static void MX_TIM3_Init(void);
static void MX_USART2_UART_Init(void);
void HAL_TIM_MspPostInit(TIM_HandleTypeDef *htim);
void StartInputTask(void *argument);
void StartControlTask(void *argument);
void StartOutputTask(void *argument);

/* USER CODE BEGIN PFP */
static void MarkStatusDirty(void);
static void StartComponentPeripherals(void);
static uint32_t ReadPotentiometerRaw(void);
static uint8_t ConvertRawToRoomLevel(uint32_t rawValue);
static uint32_t ServoAngleToPulse(uint16_t angle);
static void SetLedColor(LedColor_t color);
static void ApplyOutputsToHardware(void);
static void UpdateActiveOutputs(LedColor_t ledColor, uint8_t buzzerOn, uint16_t servoAngle);
static const char *ModeToString(RoomMode_t mode);
static const char *LedToString(LedColor_t color);
static const char *OnOffToString(uint8_t state);
static void UART_SendString(const char *message);
static void SendStatusMessage(void);
static void ProcessManualCommand(const char *command);
/* USER CODE END PFP */

/* Private user code ---------------------------------------------------------*/
/* USER CODE BEGIN 0 */
static void MarkStatusDirty(void)
{
  statusVersion++;
}

static void StartComponentPeripherals(void)
{
  /* PWM is started once and later only the compare values are updated. */
  if (HAL_TIM_PWM_Start(&htim1, TIM_CHANNEL_1) != HAL_OK)
  {
    Error_Handler();
  }

  if (HAL_TIM_PWM_Start(&htim3, TIM_CHANNEL_1) != HAL_OK)
  {
    Error_Handler();
  }

  ApplyOutputsToHardware();
}

static uint32_t ReadPotentiometerRaw(void)
{
  uint32_t rawValue = 0U;

  /* Single conversion is enough because the input task polls periodically. */
  if (HAL_ADC_Start(&hadc1) != HAL_OK)
  {
    return 0U;
  }

  if (HAL_ADC_PollForConversion(&hadc1, 10U) == HAL_OK)
  {
    rawValue = HAL_ADC_GetValue(&hadc1);
  }

  (void)HAL_ADC_Stop(&hadc1);
  return rawValue;
}

static uint8_t ConvertRawToRoomLevel(uint32_t rawValue)
{
  if (rawValue > ADC_MAX_VALUE)
  {
    rawValue = ADC_MAX_VALUE;
  }

  return (uint8_t)((rawValue * 100U) / ADC_MAX_VALUE);
}

static uint32_t ServoAngleToPulse(uint16_t angle)
{
  if (angle > 180U)
  {
    angle = 180U;
  }

  return SERVO_MIN_PULSE_US +
         (((SERVO_MAX_PULSE_US - SERVO_MIN_PULSE_US) * angle) / 180U);
}

static void SetLedColor(LedColor_t color)
{
  /* All mode indication is expressed with only green and red LEDs. */
  HAL_GPIO_WritePin(GPIOD, LD4_Pin | LD3_Pin | LD5_Pin | LD6_Pin, GPIO_PIN_RESET);

  if (color == LED_GREEN)
  {
    HAL_GPIO_WritePin(LD4_GPIO_Port, LD4_Pin, GPIO_PIN_SET);
  }
  else if (color == LED_RED)
  {
    HAL_GPIO_WritePin(LD5_GPIO_Port, LD5_Pin, GPIO_PIN_SET);
  }
}

static void ApplyOutputsToHardware(void)
{
  uint16_t servoAngle = activeServoAngle;

  /* Output task translates the shared software state into real pins/PWM. */
  SetLedColor(activeLedColor);
  __HAL_TIM_SET_COMPARE(&htim3, TIM_CHANNEL_1, activeBuzzerOn ? BUZZER_PWM_COMPARE : 0U);
  __HAL_TIM_SET_COMPARE(&htim1, TIM_CHANNEL_1, ServoAngleToPulse(servoAngle));
}

static void UpdateActiveOutputs(LedColor_t ledColor, uint8_t buzzerOn, uint16_t servoAngle)
{
  /* Status is only marked dirty when something visible actually changed. */
  if ((activeLedColor != ledColor) ||
      (activeBuzzerOn != buzzerOn) ||
      (activeServoAngle != servoAngle))
  {
    activeLedColor = ledColor;
    activeBuzzerOn = buzzerOn;
    activeServoAngle = servoAngle;
    MarkStatusDirty();
  }
}

static const char *ModeToString(RoomMode_t mode)
{
  return (mode == AUTO_MODE) ? "AUTO" : "MANUAL";
}

static const char *LedToString(LedColor_t color)
{
  switch (color)
  {
    case LED_GREEN:
      return "GREEN";

    case LED_RED:
      return "RED";

    default:
      return "OFF";
  }
}

static const char *OnOffToString(uint8_t state)
{
  return (state == 0U) ? "OFF" : "ON";
}

static void UART_SendString(const char *message)
{
  if (message != NULL)
  {
    (void)HAL_UART_Transmit(&huart2, (uint8_t *)message, (uint16_t)strlen(message), 100U);
  }
}

static void SendStatusMessage(void)
{
  char message[128];
  RoomMode_t mode = currentMode;
  uint8_t level = roomLevel;
  uint32_t rawValue = potRawValue;
  uint8_t buzzerOn = activeBuzzerOn;
  uint16_t servoAngle = activeServoAngle;
  LedColor_t ledColor = activeLedColor;
  const char *stateText = (mode == AUTO_MODE) ? (alarmActive ? "ALARM" : "NORMAL") : "MANUAL";

  /* UART output gives a quick snapshot for serial monitor debugging. */
  (void)snprintf(message,
                 sizeof(message),
                 "MODE:%s LEVEL:%u RAW:%lu STATE:%s LED:%s BUZZER:%s SERVO:%u\r\n",
                 ModeToString(mode),
                 level,
                 (unsigned long)rawValue,
                 stateText,
                 LedToString(ledColor),
                 OnOffToString(buzzerOn),
                 servoAngle);

  UART_SendString(message);
}

static void ProcessManualCommand(const char *command)
{
  if ((command == NULL) || (command[0] == '\0'))
  {
    return;
  }

  /* Manual commands are intentionally ignored while AUTO owns the system. */
  if (currentMode != MANUAL_MODE)
  {
    UART_SendString("IGNORED:AUTO MODE ACTIVE\r\n");
    return;
  }

  if (strcmp(command, "LED:RED") == 0)
  {
    manualLedColor = LED_RED;
    UART_SendString("OK:LED RED\r\n");
  }
  else if (strcmp(command, "LED:GREEN") == 0)
  {
    manualLedColor = LED_GREEN;
    UART_SendString("OK:LED GREEN\r\n");
  }
  else if (strcmp(command, "BUZZER:ON") == 0)
  {
    manualBuzzerOn = 1U;
    UART_SendString("OK:BUZZER ON\r\n");
  }
  else if (strcmp(command, "BUZZER:OFF") == 0)
  {
    manualBuzzerOn = 0U;
    UART_SendString("OK:BUZZER OFF\r\n");
  }
  else if (strcmp(command, "SERVO:90") == 0)
  {
    manualServoAngle = 90U;
    UART_SendString("OK:SERVO 90\r\n");
  }
  else if (strcmp(command, "SERVO:0") == 0)
  {
    manualServoAngle = 0U;
    UART_SendString("OK:SERVO 0\r\n");
  }
  else
  {
    UART_SendString("ERR:UNKNOWN COMMAND\r\n");
    return;
  }

  MarkStatusDirty();
}
/* USER CODE END 0 */

/**
  * @brief  The application entry point.
  * @retval int
  */
int main(void)
{

  /* USER CODE BEGIN 1 */

  /* USER CODE END 1 */

  /* MCU Configuration--------------------------------------------------------*/

  /* Reset of all peripherals, Initializes the Flash interface and the Systick. */
  HAL_Init();

  /* USER CODE BEGIN Init */

  /* USER CODE END Init */

  /* Configure the system clock */
  SystemClock_Config();

  /* USER CODE BEGIN SysInit */

  /* USER CODE END SysInit */

  /* Initialize all configured peripherals */
  MX_GPIO_Init();
  MX_ADC1_Init();
  MX_TIM1_Init();
  MX_TIM3_Init();
  MX_USART2_UART_Init();
  /* USER CODE BEGIN 2 */
  StartComponentPeripherals();

  /* USER CODE END 2 */

  /* Init scheduler */
  osKernelInitialize();

  /* USER CODE BEGIN RTOS_MUTEX */
  /* add mutexes, ... */
  /* USER CODE END RTOS_MUTEX */

  /* USER CODE BEGIN RTOS_SEMAPHORES */
  /* add semaphores, ... */
  /* USER CODE END RTOS_SEMAPHORES */

  /* USER CODE BEGIN RTOS_TIMERS */
  /* start timers, add new ones, ... */
  /* USER CODE END RTOS_TIMERS */

  /* USER CODE BEGIN RTOS_QUEUES */
  /* add queues, ... */
  /* USER CODE END RTOS_QUEUES */

  /* Create the thread(s) */
  inputTaskHandle = osThreadNew(StartInputTask, NULL, &inputTask_attributes);
  controlTaskHandle = osThreadNew(StartControlTask, NULL, &controlTask_attributes);
  outputTaskHandle = osThreadNew(StartOutputTask, NULL, &outputTask_attributes);

  /* USER CODE BEGIN RTOS_THREADS */
  /* add threads, ... */
  /* USER CODE END RTOS_THREADS */

  /* USER CODE BEGIN RTOS_EVENTS */
  /* add events, ... */
  /* USER CODE END RTOS_EVENTS */

  /* Start scheduler */
  osKernelStart();

  /* We should never get here as control is now taken by the scheduler */

  /* Infinite loop */
  /* USER CODE BEGIN WHILE */
  while (1)
  {
    /* USER CODE END WHILE */

    /* USER CODE BEGIN 3 */
  }
  /* USER CODE END 3 */
}

/**
  * @brief System Clock Configuration
  * @retval None
  */
void SystemClock_Config(void)
{
  RCC_OscInitTypeDef RCC_OscInitStruct = {0};
  RCC_ClkInitTypeDef RCC_ClkInitStruct = {0};

  /** Configure the main internal regulator output voltage
  */
  __HAL_RCC_PWR_CLK_ENABLE();
  __HAL_PWR_VOLTAGESCALING_CONFIG(PWR_REGULATOR_VOLTAGE_SCALE1);

  /** Initializes the RCC Oscillators according to the specified parameters
  * in the RCC_OscInitTypeDef structure.
  */
  RCC_OscInitStruct.OscillatorType = RCC_OSCILLATORTYPE_HSE;
  RCC_OscInitStruct.HSEState = RCC_HSE_ON;
  RCC_OscInitStruct.PLL.PLLState = RCC_PLL_ON;
  RCC_OscInitStruct.PLL.PLLSource = RCC_PLLSOURCE_HSE;
  RCC_OscInitStruct.PLL.PLLM = 8;
  RCC_OscInitStruct.PLL.PLLN = 336;
  RCC_OscInitStruct.PLL.PLLP = RCC_PLLP_DIV2;
  RCC_OscInitStruct.PLL.PLLQ = 7;
  if (HAL_RCC_OscConfig(&RCC_OscInitStruct) != HAL_OK)
  {
    Error_Handler();
  }

  /** Initializes the CPU, AHB and APB buses clocks
  */
  RCC_ClkInitStruct.ClockType = RCC_CLOCKTYPE_HCLK | RCC_CLOCKTYPE_SYSCLK
                              | RCC_CLOCKTYPE_PCLK1 | RCC_CLOCKTYPE_PCLK2;
  RCC_ClkInitStruct.SYSCLKSource = RCC_SYSCLKSOURCE_PLLCLK;
  RCC_ClkInitStruct.AHBCLKDivider = RCC_SYSCLK_DIV1;
  RCC_ClkInitStruct.APB1CLKDivider = RCC_HCLK_DIV4;
  RCC_ClkInitStruct.APB2CLKDivider = RCC_HCLK_DIV2;

  if (HAL_RCC_ClockConfig(&RCC_ClkInitStruct, FLASH_LATENCY_5) != HAL_OK)
  {
    Error_Handler();
  }
}

/**
  * @brief ADC1 Initialization Function
  * @param None
  * @retval None
  */
static void MX_ADC1_Init(void)
{
  ADC_ChannelConfTypeDef sConfig = {0};

  /* Only one ADC channel is needed because pot simulates the room level. */
  hadc1.Instance = ADC1;
  hadc1.Init.ClockPrescaler = ADC_CLOCK_SYNC_PCLK_DIV4;
  hadc1.Init.Resolution = ADC_RESOLUTION_12B;
  hadc1.Init.ScanConvMode = DISABLE;
  hadc1.Init.ContinuousConvMode = DISABLE;
  hadc1.Init.DiscontinuousConvMode = DISABLE;
  hadc1.Init.ExternalTrigConvEdge = ADC_EXTERNALTRIGCONVEDGE_NONE;
  hadc1.Init.ExternalTrigConv = ADC_SOFTWARE_START;
  hadc1.Init.DataAlign = ADC_DATAALIGN_RIGHT;
  hadc1.Init.NbrOfConversion = 1;
  hadc1.Init.DMAContinuousRequests = DISABLE;
  hadc1.Init.EOCSelection = ADC_EOC_SINGLE_CONV;
  if (HAL_ADC_Init(&hadc1) != HAL_OK)
  {
    Error_Handler();
  }

  sConfig.Channel = ADC_CHANNEL_1;
  sConfig.Rank = 1;
  sConfig.SamplingTime = ADC_SAMPLETIME_84CYCLES;
  if (HAL_ADC_ConfigChannel(&hadc1, &sConfig) != HAL_OK)
  {
    Error_Handler();
  }
}

/**
  * @brief TIM1 Initialization Function
  * @param None
  * @retval None
  */
static void MX_TIM1_Init(void)
{
  TIM_ClockConfigTypeDef sClockSourceConfig = {0};
  TIM_MasterConfigTypeDef sMasterConfig = {0};
  TIM_OC_InitTypeDef sConfigOC = {0};

  /* 50 Hz PWM matches the SG90 servo control signal. */
  htim1.Instance = TIM1;
  htim1.Init.Prescaler = 167;
  htim1.Init.CounterMode = TIM_COUNTERMODE_UP;
  htim1.Init.Period = 19999;
  htim1.Init.ClockDivision = TIM_CLOCKDIVISION_DIV1;
  htim1.Init.RepetitionCounter = 0;
  htim1.Init.AutoReloadPreload = TIM_AUTORELOAD_PRELOAD_DISABLE;
  if (HAL_TIM_Base_Init(&htim1) != HAL_OK)
  {
    Error_Handler();
  }
  sClockSourceConfig.ClockSource = TIM_CLOCKSOURCE_INTERNAL;
  if (HAL_TIM_ConfigClockSource(&htim1, &sClockSourceConfig) != HAL_OK)
  {
    Error_Handler();
  }
  if (HAL_TIM_PWM_Init(&htim1) != HAL_OK)
  {
    Error_Handler();
  }
  sMasterConfig.MasterOutputTrigger = TIM_TRGO_RESET;
  sMasterConfig.MasterSlaveMode = TIM_MASTERSLAVEMODE_DISABLE;
  if (HAL_TIMEx_MasterConfigSynchronization(&htim1, &sMasterConfig) != HAL_OK)
  {
    Error_Handler();
  }
  sConfigOC.OCMode = TIM_OCMODE_PWM1;
  sConfigOC.Pulse = ServoAngleToPulse(0U);
  sConfigOC.OCPolarity = TIM_OCPOLARITY_HIGH;
  sConfigOC.OCNPolarity = TIM_OCNPOLARITY_HIGH;
  sConfigOC.OCFastMode = TIM_OCFAST_DISABLE;
  sConfigOC.OCIdleState = TIM_OCIDLESTATE_RESET;
  sConfigOC.OCNIdleState = TIM_OCNIDLESTATE_RESET;
  if (HAL_TIM_PWM_ConfigChannel(&htim1, &sConfigOC, TIM_CHANNEL_1) != HAL_OK)
  {
    Error_Handler();
  }
  HAL_TIM_MspPostInit(&htim1);
}

/**
  * @brief TIM3 Initialization Function
  * @param None
  * @retval None
  */
static void MX_TIM3_Init(void)
{
  TIM_ClockConfigTypeDef sClockSourceConfig = {0};
  TIM_MasterConfigTypeDef sMasterConfig = {0};
  TIM_OC_InitTypeDef sConfigOC = {0};

  /* Buzzer is driven with a simple fixed-duty PWM tone. */
  htim3.Instance = TIM3;
  htim3.Init.Prescaler = 83;
  htim3.Init.CounterMode = TIM_COUNTERMODE_UP;
  htim3.Init.Period = 999;
  htim3.Init.ClockDivision = TIM_CLOCKDIVISION_DIV1;
  htim3.Init.AutoReloadPreload = TIM_AUTORELOAD_PRELOAD_DISABLE;
  if (HAL_TIM_Base_Init(&htim3) != HAL_OK)
  {
    Error_Handler();
  }
  sClockSourceConfig.ClockSource = TIM_CLOCKSOURCE_INTERNAL;
  if (HAL_TIM_ConfigClockSource(&htim3, &sClockSourceConfig) != HAL_OK)
  {
    Error_Handler();
  }
  if (HAL_TIM_PWM_Init(&htim3) != HAL_OK)
  {
    Error_Handler();
  }
  sMasterConfig.MasterOutputTrigger = TIM_TRGO_RESET;
  sMasterConfig.MasterSlaveMode = TIM_MASTERSLAVEMODE_DISABLE;
  if (HAL_TIMEx_MasterConfigSynchronization(&htim3, &sMasterConfig) != HAL_OK)
  {
    Error_Handler();
  }
  sConfigOC.OCMode = TIM_OCMODE_PWM1;
  sConfigOC.Pulse = 0;
  sConfigOC.OCPolarity = TIM_OCPOLARITY_HIGH;
  sConfigOC.OCFastMode = TIM_OCFAST_DISABLE;
  if (HAL_TIM_PWM_ConfigChannel(&htim3, &sConfigOC, TIM_CHANNEL_1) != HAL_OK)
  {
    Error_Handler();
  }
  HAL_TIM_MspPostInit(&htim3);
}

/**
  * @brief USART2 Initialization Function
  * @param None
  * @retval None
  */
static void MX_USART2_UART_Init(void)
{
  /* UART is used for status output and simple MANUAL mode commands. */
  huart2.Instance = USART2;
  huart2.Init.BaudRate = 115200;
  huart2.Init.WordLength = UART_WORDLENGTH_8B;
  huart2.Init.StopBits = UART_STOPBITS_1;
  huart2.Init.Parity = UART_PARITY_NONE;
  huart2.Init.Mode = UART_MODE_TX_RX;
  huart2.Init.HwFlowCtl = UART_HWCONTROL_NONE;
  huart2.Init.OverSampling = UART_OVERSAMPLING_16;
  if (HAL_UART_Init(&huart2) != HAL_OK)
  {
    Error_Handler();
  }
}

/**
  * @brief GPIO Initialization Function
  * @param None
  * @retval None
  */
static void MX_GPIO_Init(void)
{
  GPIO_InitTypeDef GPIO_InitStruct = {0};

  /* GPIO Ports Clock Enable */
  __HAL_RCC_GPIOE_CLK_ENABLE();
  __HAL_RCC_GPIOC_CLK_ENABLE();
  __HAL_RCC_GPIOH_CLK_ENABLE();
  __HAL_RCC_GPIOA_CLK_ENABLE();
  __HAL_RCC_GPIOB_CLK_ENABLE();
  __HAL_RCC_GPIOD_CLK_ENABLE();

  /*Configure GPIO pin Output Level */
  HAL_GPIO_WritePin(CS_I2C_SPI_GPIO_Port, CS_I2C_SPI_Pin, GPIO_PIN_RESET);

  /*Configure GPIO pin Output Level */
  HAL_GPIO_WritePin(OTG_FS_PowerSwitchOn_GPIO_Port, OTG_FS_PowerSwitchOn_Pin, GPIO_PIN_SET);

  /*Configure GPIO pin Output Level */
  HAL_GPIO_WritePin(GPIOD, LD4_Pin | LD3_Pin | LD5_Pin | LD6_Pin
                          | Audio_RST_Pin, GPIO_PIN_RESET);

  /*Configure GPIO pin : CS_I2C_SPI_Pin */
  GPIO_InitStruct.Pin = CS_I2C_SPI_Pin;
  GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
  HAL_GPIO_Init(CS_I2C_SPI_GPIO_Port, &GPIO_InitStruct);

  /*Configure GPIO pin : OTG_FS_PowerSwitchOn_Pin */
  GPIO_InitStruct.Pin = OTG_FS_PowerSwitchOn_Pin;
  GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
  HAL_GPIO_Init(OTG_FS_PowerSwitchOn_GPIO_Port, &GPIO_InitStruct);

  /*Configure GPIO pin : PDM_OUT_Pin */
  GPIO_InitStruct.Pin = PDM_OUT_Pin;
  GPIO_InitStruct.Mode = GPIO_MODE_AF_PP;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
  GPIO_InitStruct.Alternate = GPIO_AF5_SPI2;
  HAL_GPIO_Init(PDM_OUT_GPIO_Port, &GPIO_InitStruct);

  /*Configure GPIO pin : B1_Pin */
  GPIO_InitStruct.Pin = B1_Pin;
  GPIO_InitStruct.Mode = GPIO_MODE_INPUT;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  HAL_GPIO_Init(B1_GPIO_Port, &GPIO_InitStruct);

  /*Configure GPIO pin : BOOT1_Pin */
  GPIO_InitStruct.Pin = BOOT1_Pin;
  GPIO_InitStruct.Mode = GPIO_MODE_INPUT;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  HAL_GPIO_Init(BOOT1_GPIO_Port, &GPIO_InitStruct);

  /*Configure GPIO pin : CLK_IN_Pin */
  GPIO_InitStruct.Pin = CLK_IN_Pin;
  GPIO_InitStruct.Mode = GPIO_MODE_AF_PP;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
  GPIO_InitStruct.Alternate = GPIO_AF5_SPI2;
  HAL_GPIO_Init(CLK_IN_GPIO_Port, &GPIO_InitStruct);

  /*Configure GPIO pins : LD4_Pin LD3_Pin LD5_Pin LD6_Pin
                           Audio_RST_Pin */
  GPIO_InitStruct.Pin = LD4_Pin | LD3_Pin | LD5_Pin | LD6_Pin
                          | Audio_RST_Pin;
  GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
  HAL_GPIO_Init(GPIOD, &GPIO_InitStruct);

  /*Configure GPIO pin : OTG_FS_OverCurrent_Pin */
  GPIO_InitStruct.Pin = OTG_FS_OverCurrent_Pin;
  GPIO_InitStruct.Mode = GPIO_MODE_INPUT;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  HAL_GPIO_Init(OTG_FS_OverCurrent_GPIO_Port, &GPIO_InitStruct);

  /*Configure GPIO pin : MEMS_INT2_Pin */
  GPIO_InitStruct.Pin = MEMS_INT2_Pin;
  GPIO_InitStruct.Mode = GPIO_MODE_EVT_RISING;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  HAL_GPIO_Init(MEMS_INT2_GPIO_Port, &GPIO_InitStruct);
}

/* USER CODE BEGIN 4 */

/* USER CODE END 4 */

/* USER CODE BEGIN Header_StartInputTask */
/**
  * @brief  Function implementing the inputTask thread.
  * @param  argument: Not used
  * @retval None
  */
/* USER CODE END Header_StartInputTask */
void StartInputTask(void *argument)
{
  GPIO_PinState previousButtonState = HAL_GPIO_ReadPin(B1_GPIO_Port, B1_Pin);

  (void)argument;

  for (;;)
  {
    GPIO_PinState currentButtonState;

    /* Input task owns the sensors and the physical mode button. */
    potRawValue = ReadPotentiometerRaw();
    roomLevel = ConvertRawToRoomLevel(potRawValue);

    currentButtonState = HAL_GPIO_ReadPin(B1_GPIO_Port, B1_Pin);

    if ((currentButtonState == GPIO_PIN_SET) && (previousButtonState == GPIO_PIN_RESET))
    {
      osDelay(30U);

      if (HAL_GPIO_ReadPin(B1_GPIO_Port, B1_Pin) == GPIO_PIN_SET)
      {
        /* One button press toggles the full system between AUTO and MANUAL. */
        currentMode = (currentMode == AUTO_MODE) ? MANUAL_MODE : AUTO_MODE;
        MarkStatusDirty();

        while (HAL_GPIO_ReadPin(B1_GPIO_Port, B1_Pin) == GPIO_PIN_SET)
        {
          osDelay(10U);
        }
      }
    }

    previousButtonState = HAL_GPIO_ReadPin(B1_GPIO_Port, B1_Pin);
    osDelay(100U);
  }
}

/* USER CODE BEGIN Header_StartControlTask */
/**
  * @brief Function implementing the controlTask thread.
  * @param argument: Not used
  * @retval None
  */
/* USER CODE END Header_StartControlTask */
void StartControlTask(void *argument)
{
  (void)argument;

  for (;;)
  {
    /* Control task decides which outputs should be active, but does not touch pins. */
    if (currentMode == AUTO_MODE)
    {
      uint8_t newAlarmState = (roomLevel >= ROOM_LEVEL_THRESHOLD) ? 1U : 0U;

      if (alarmActive != newAlarmState)
      {
        alarmActive = newAlarmState;
        MarkStatusDirty();
      }

      if (newAlarmState != 0U)
      {
        /* Threshold reached: enter alarm behavior in AUTO mode. */
        UpdateActiveOutputs(LED_RED, 1U, 90U);
      }
      else
      {
        UpdateActiveOutputs(LED_GREEN, 0U, 0U);
      }
    }
    else
    {
      /* MANUAL mode mirrors the last valid UART command set. */
      if (alarmActive != 0U)
      {
        alarmActive = 0U;
        MarkStatusDirty();
      }

      UpdateActiveOutputs(manualLedColor, manualBuzzerOn, manualServoAngle);
    }

    osDelay(100U);
  }
}

/* USER CODE BEGIN Header_StartOutputTask */
/**
  * @brief Function implementing the outputTask thread.
  * @param argument: Not used
  * @retval None
  */
/* USER CODE END Header_StartOutputTask */
void StartOutputTask(void *argument)
{
  char rxBuffer[UART_RX_BUFFER_SIZE];
  uint32_t lastReportedVersion = UINT32_MAX;
  uint32_t lastReportTick = 0U;
  uint8_t rxIndex = 0U;

  (void)argument;
  memset(rxBuffer, 0, sizeof(rxBuffer));

  for (;;)
  {
    uint8_t receivedByte;

    /* Output task also collects UART bytes so parsing stays in one place. */
    if (HAL_UART_Receive(&huart2, &receivedByte, 1U, 20U) == HAL_OK)
    {
      if ((receivedByte == '\r') || (receivedByte == '\n'))
      {
        if (rxIndex > 0U)
        {
          rxBuffer[rxIndex] = '\0';
          ProcessManualCommand(rxBuffer);
          rxIndex = 0U;
        }
      }
      else if (rxIndex < (UART_RX_BUFFER_SIZE - 1U))
      {
        rxBuffer[rxIndex] = (char)receivedByte;
        rxIndex++;
      }
      else
      {
        rxIndex = 0U;
        memset(rxBuffer, 0, sizeof(rxBuffer));
        UART_SendString("ERR:COMMAND TOO LONG\r\n");
      }
    }

    ApplyOutputsToHardware();

    /* Send status when something changed, plus a periodic heartbeat. */
    if ((lastReportedVersion != statusVersion) || ((HAL_GetTick() - lastReportTick) >= 1000U))
    {
      SendStatusMessage();
      lastReportedVersion = statusVersion;
      lastReportTick = HAL_GetTick();
    }

    osDelay(20U);
  }
}

/**
  * @brief  This function is executed in case of error occurrence.
  * @retval None
  */
void Error_Handler(void)
{
  /* USER CODE BEGIN Error_Handler_Debug */
  __disable_irq();
  while (1)
  {
  }
  /* USER CODE END Error_Handler_Debug */
}

#ifdef USE_FULL_ASSERT
/**
  * @brief  Reports the name of the source file and the source line number
  *         where the assert_param error has occurred.
  * @param  file: pointer to the source file name
  * @param  line: assert_param error line source number
  * @retval None
  */
void assert_failed(uint8_t *file, uint32_t line)
{
  /* USER CODE BEGIN 6 */
  /* User can add his own implementation to report the file name and line number,
     ex: printf("Wrong parameters value: file %s on line %d\r\n", file, line) */
  /* USER CODE END 6 */
}
#endif /* USE_FULL_ASSERT */
