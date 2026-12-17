/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file           : main.c
  * @brief          : Spotify joystick controller with 16x2 HD44780 LCD
  ******************************************************************************
  */
/* USER CODE END Header */

#include "main.h"

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */
#include <string.h>
/* USER CODE END Includes */

/* Private define ------------------------------------------------------------*/
/* USER CODE BEGIN PD */
#define JOYSTICK_LOW_THRESHOLD    1000U
#define JOYSTICK_HIGH_THRESHOLD   3000U
#define VOLUME_REPEAT_MS           180U
#define BUTTON_DEBOUNCE_MS          30U
#define LCD_SCROLL_MS              350U
#define TRACK_TEXT_SIZE             64U
#define SERIAL_LINE_SIZE           140U
/* USER CODE END PD */

/* Private variables ---------------------------------------------------------*/
ADC_HandleTypeDef hadc1;
UART_HandleTypeDef huart2;

/* USER CODE BEGIN PV */
typedef enum
{
    JOY_CENTER = 0,
    JOY_LEFT,
    JOY_RIGHT,
    JOY_UP,
    JOY_DOWN
} JoystickDirection;

static char songTitle[TRACK_TEXT_SIZE] = "Waiting for PC";
static char songArtist[TRACK_TEXT_SIZE] = "Start controller";
static uint32_t lcdScrollPosition = 0U;
static uint32_t lastLcdUpdate = 0U;
static uint8_t uartRxByte = 0U;
static char uartRxLine[SERIAL_LINE_SIZE];
static volatile uint32_t uartRxLength = 0U;
static volatile uint8_t uartLineReady = 0U;
/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
void SystemClock_Config(void);
static void MX_GPIO_Init(void);
static void MX_ADC1_Init(void);
static void MX_USART2_UART_Init(void);

/* USER CODE BEGIN PFP */
static void LCD_PulseEnable(void);
static void LCD_Write4(uint8_t value);
static void LCD_Send(uint8_t value, uint8_t rs);
static void LCD_Command(uint8_t command);
static void LCD_Character(char character);
static void LCD_Init(void);
static void LCD_SetCursor(uint8_t row, uint8_t column);
static void LCD_WriteWindow(const char *text, uint32_t position);
static void LCD_ShowTrack(void);
static uint32_t Joystick_ReadADC(uint32_t channel);
static void PC_SendCommand(const char *command);
static void PC_ProcessLine(char *line);
static void PC_StartReceiving(void);
static void PC_ReadIncoming(void);
static void Joystick_Update(void);
/* USER CODE END PFP */

/* USER CODE BEGIN 0 */
static void LCD_PulseEnable(void)
{
    HAL_GPIO_WritePin(LCD_E_GPIO_Port, LCD_E_Pin, GPIO_PIN_SET);
    HAL_Delay(1U);
    HAL_GPIO_WritePin(LCD_E_GPIO_Port, LCD_E_Pin, GPIO_PIN_RESET);
    HAL_Delay(1U);
}

static void LCD_Write4(uint8_t value)
{
    if ((value & 0x01U) != 0U)
        HAL_GPIO_WritePin(LCD_D4_GPIO_Port, LCD_D4_Pin, GPIO_PIN_SET);
    else
        HAL_GPIO_WritePin(LCD_D4_GPIO_Port, LCD_D4_Pin, GPIO_PIN_RESET);

    if ((value & 0x02U) != 0U)
        HAL_GPIO_WritePin(LCD_D5_GPIO_Port, LCD_D5_Pin, GPIO_PIN_SET);
    else
        HAL_GPIO_WritePin(LCD_D5_GPIO_Port, LCD_D5_Pin, GPIO_PIN_RESET);

    if ((value & 0x04U) != 0U)
        HAL_GPIO_WritePin(LCD_D6_GPIO_Port, LCD_D6_Pin, GPIO_PIN_SET);
    else
        HAL_GPIO_WritePin(LCD_D6_GPIO_Port, LCD_D6_Pin, GPIO_PIN_RESET);

    if ((value & 0x08U) != 0U)
        HAL_GPIO_WritePin(LCD_D7_GPIO_Port, LCD_D7_Pin, GPIO_PIN_SET);
    else
        HAL_GPIO_WritePin(LCD_D7_GPIO_Port, LCD_D7_Pin, GPIO_PIN_RESET);

    LCD_PulseEnable();
}

static void LCD_Send(uint8_t value, uint8_t rs)
{
    if (rs != 0U)
        HAL_GPIO_WritePin(LCD_RS_GPIO_Port, LCD_RS_Pin, GPIO_PIN_SET);
    else
        HAL_GPIO_WritePin(LCD_RS_GPIO_Port, LCD_RS_Pin, GPIO_PIN_RESET);

    LCD_Write4((uint8_t)(value >> 4U));
    LCD_Write4((uint8_t)(value & 0x0FU));
}

static void LCD_Command(uint8_t command)
{
    LCD_Send(command, 0U);

    if ((command == 0x01U) || (command == 0x02U))
        HAL_Delay(2U);
}

static void LCD_Character(char character)
{
    LCD_Send((uint8_t)character, 1U);
}

static void LCD_Init(void)
{
    HAL_Delay(50U);
    HAL_GPIO_WritePin(LCD_RS_GPIO_Port, LCD_RS_Pin, GPIO_PIN_RESET);
    HAL_GPIO_WritePin(LCD_E_GPIO_Port, LCD_E_Pin, GPIO_PIN_RESET);

    LCD_Write4(0x03U);
    HAL_Delay(5U);
    LCD_Write4(0x03U);
    HAL_Delay(1U);
    LCD_Write4(0x03U);
    HAL_Delay(1U);
    LCD_Write4(0x02U);
    HAL_Delay(1U);

    LCD_Command(0x28U); /* 4-bit mode, two lines, 5x8 font. */
    LCD_Command(0x0CU); /* Display on, cursor off. */
    LCD_Command(0x06U); /* Move cursor right after each character. */
    LCD_Command(0x01U); /* Clear display. */
}

static void LCD_SetCursor(uint8_t row, uint8_t column)
{
    uint8_t address = column;

    if (row == 1U)
        address = (uint8_t)(0x40U + column);

    LCD_Command((uint8_t)(0x80U | address));
}

static void LCD_WriteWindow(const char *text, uint32_t position)
{
    uint32_t length = (uint32_t)strlen(text);
    uint32_t cycleLength;
    uint32_t index;
    uint32_t i;

    if (length <= 16U)
    {
        for (i = 0U; i < 16U; i++)
            LCD_Character((i < length) ? text[i] : ' ');

        return;
    }

    cycleLength = length + 3U;
    for (i = 0U; i < 16U; i++)
    {
        index = (position + i) % cycleLength;
        LCD_Character((index < length) ? text[index] : ' ');
    }
}

static void LCD_ShowTrack(void)
{
    uint32_t now = HAL_GetTick();

    if ((now - lastLcdUpdate) < LCD_SCROLL_MS)
        return;

    lastLcdUpdate = now;
    LCD_SetCursor(0U, 0U);
    LCD_WriteWindow(songTitle, lcdScrollPosition);
    LCD_SetCursor(1U, 0U);
    LCD_WriteWindow(songArtist, lcdScrollPosition);
    lcdScrollPosition++;
}

static uint32_t Joystick_ReadADC(uint32_t channel)
{
    ADC_ChannelConfTypeDef config = {0};
    uint32_t result = 2048U;

    config.Channel = channel;
    config.Rank = 1U;
    config.SamplingTime = ADC_SAMPLETIME_84CYCLES;

    if (HAL_ADC_ConfigChannel(&hadc1, &config) != HAL_OK)
        Error_Handler();

    if (HAL_ADC_Start(&hadc1) != HAL_OK)
        Error_Handler();

    if (HAL_ADC_PollForConversion(&hadc1, 10U) == HAL_OK)
        result = HAL_ADC_GetValue(&hadc1);

    (void)HAL_ADC_Stop(&hadc1);
    return result;
}

static void PC_SendCommand(const char *command)
{
    (void)HAL_UART_Transmit(&huart2,
                            (uint8_t *)command,
                            (uint16_t)strlen(command),
                            100U);
}

static void PC_ProcessLine(char *line)
{
    char *separator;

    if (strncmp(line, "TRACK|", 6U) != 0)
        return;

    line += 6;
    separator = strchr(line, '|');
    if (separator == NULL)
        return;

    *separator = '\0';
    separator++;

    strncpy(songTitle, line, TRACK_TEXT_SIZE - 1U);
    songTitle[TRACK_TEXT_SIZE - 1U] = '\0';
    strncpy(songArtist, separator, TRACK_TEXT_SIZE - 1U);
    songArtist[TRACK_TEXT_SIZE - 1U] = '\0';

    lcdScrollPosition = 0U;
    lastLcdUpdate = 0U;
}

static void PC_StartReceiving(void)
{
    HAL_NVIC_SetPriority(USART2_IRQn, 0U, 0U);
    HAL_NVIC_EnableIRQ(USART2_IRQn);

    if (HAL_UART_Receive_IT(&huart2, &uartRxByte, 1U) != HAL_OK)
        Error_Handler();
}

static void PC_ReadIncoming(void)
{
    if (uartLineReady == 0U)
        return;

    PC_ProcessLine(uartRxLine);

    __disable_irq();
    uartRxLength = 0U;
    uartLineReady = 0U;
    __enable_irq();
}

void USART2_IRQHandler(void)
{
    HAL_UART_IRQHandler(&huart2);
}

void HAL_UART_RxCpltCallback(UART_HandleTypeDef *huart)
{
    if (huart->Instance != USART2)
        return;

    if (uartLineReady == 0U)
    {
        if (uartRxByte == (uint8_t)'\n')
        {
            uartRxLine[uartRxLength] = '\0';
            uartLineReady = 1U;
        }
        else if (uartRxByte != (uint8_t)'\r')
        {
            if (uartRxLength < (SERIAL_LINE_SIZE - 1U))
            {
                uartRxLine[uartRxLength] = (char)uartRxByte;
                uartRxLength++;
            }
            else
            {
                uartRxLength = 0U;
            }
        }
    }

    (void)HAL_UART_Receive_IT(&huart2, &uartRxByte, 1U);
}

void HAL_UART_ErrorCallback(UART_HandleTypeDef *huart)
{
    if (huart->Instance == USART2)
    {
        __HAL_UART_CLEAR_OREFLAG(huart);
        (void)HAL_UART_Receive_IT(&huart2, &uartRxByte, 1U);
    }
}

static void Joystick_Update(void)
{
    static JoystickDirection previousDirection = JOY_CENTER;
    static uint32_t lastVolumeTime = 0U;
    static GPIO_PinState previousRawButton = GPIO_PIN_SET;
    static GPIO_PinState stableButton = GPIO_PIN_SET;
    static uint32_t buttonChangedTime = 0U;
    uint32_t now = HAL_GetTick();
    uint32_t x = Joystick_ReadADC(ADC_CHANNEL_12);
    uint32_t y = Joystick_ReadADC(ADC_CHANNEL_13);
    JoystickDirection direction = JOY_CENTER;
    GPIO_PinState rawButton;

    if (x < JOYSTICK_LOW_THRESHOLD)
        direction = JOY_LEFT;
    else if (x > JOYSTICK_HIGH_THRESHOLD)
        direction = JOY_RIGHT;
    else if (y > JOYSTICK_HIGH_THRESHOLD)
        direction = JOY_UP;
    else if (y < JOYSTICK_LOW_THRESHOLD)
        direction = JOY_DOWN;

    if ((direction == JOY_LEFT) && (previousDirection != JOY_LEFT))
        PC_SendCommand("PREVIOUS\n");
    else if ((direction == JOY_RIGHT) && (previousDirection != JOY_RIGHT))
        PC_SendCommand("NEXT\n");

    if ((direction == JOY_UP) &&
        ((previousDirection != JOY_UP) ||
         ((now - lastVolumeTime) >= VOLUME_REPEAT_MS)))
    {
        PC_SendCommand("VOLUME_UP\n");
        lastVolumeTime = now;
    }
    else if ((direction == JOY_DOWN) &&
             ((previousDirection != JOY_DOWN) ||
              ((now - lastVolumeTime) >= VOLUME_REPEAT_MS)))
    {
        PC_SendCommand("VOLUME_DOWN\n");
        lastVolumeTime = now;
    }

    previousDirection = direction;
    rawButton = HAL_GPIO_ReadPin(JOY_SW_GPIO_Port, JOY_SW_Pin);

    if (rawButton != previousRawButton)
    {
        previousRawButton = rawButton;
        buttonChangedTime = now;
    }

    if (((now - buttonChangedTime) >= BUTTON_DEBOUNCE_MS) &&
        (rawButton != stableButton))
    {
        stableButton = rawButton;

        if (stableButton == GPIO_PIN_RESET)
            PC_SendCommand("PLAY_PAUSE\n");
    }
}
/* USER CODE END 0 */

int main(void)
{
    HAL_Init();
    SystemClock_Config();
    MX_GPIO_Init();
    MX_ADC1_Init();
    MX_USART2_UART_Init();

    /* USER CODE BEGIN 2 */
    LCD_Init();
    PC_StartReceiving();
    PC_SendCommand("READY\n");
    /* USER CODE END 2 */

    /* USER CODE BEGIN WHILE */
    while (1)
    {
        PC_ReadIncoming();
        Joystick_Update();
        LCD_ShowTrack();
        HAL_Delay(10U);
        /* USER CODE END WHILE */

        /* USER CODE BEGIN 3 */
    }
    /* USER CODE END 3 */
}

void SystemClock_Config(void)
{
    RCC_OscInitTypeDef RCC_OscInitStruct = {0};
    RCC_ClkInitTypeDef RCC_ClkInitStruct = {0};

    __HAL_RCC_PWR_CLK_ENABLE();
    __HAL_PWR_VOLTAGESCALING_CONFIG(PWR_REGULATOR_VOLTAGE_SCALE2);

    RCC_OscInitStruct.OscillatorType = RCC_OSCILLATORTYPE_HSE;
    RCC_OscInitStruct.HSEState = RCC_HSE_BYPASS;
    RCC_OscInitStruct.PLL.PLLState = RCC_PLL_ON;
    RCC_OscInitStruct.PLL.PLLSource = RCC_PLLSOURCE_HSE;
    RCC_OscInitStruct.PLL.PLLM = 8U;
    RCC_OscInitStruct.PLL.PLLN = 336U;
    RCC_OscInitStruct.PLL.PLLP = RCC_PLLP_DIV4;
    RCC_OscInitStruct.PLL.PLLQ = 7U;

    if (HAL_RCC_OscConfig(&RCC_OscInitStruct) != HAL_OK)
        Error_Handler();

    RCC_ClkInitStruct.ClockType = RCC_CLOCKTYPE_HCLK |
                                  RCC_CLOCKTYPE_SYSCLK |
                                  RCC_CLOCKTYPE_PCLK1 |
                                  RCC_CLOCKTYPE_PCLK2;
    RCC_ClkInitStruct.SYSCLKSource = RCC_SYSCLKSOURCE_PLLCLK;
    RCC_ClkInitStruct.AHBCLKDivider = RCC_SYSCLK_DIV1;
    RCC_ClkInitStruct.APB1CLKDivider = RCC_HCLK_DIV2;
    RCC_ClkInitStruct.APB2CLKDivider = RCC_HCLK_DIV1;

    if (HAL_RCC_ClockConfig(&RCC_ClkInitStruct, FLASH_LATENCY_2) != HAL_OK)
        Error_Handler();
}

static void MX_ADC1_Init(void)
{
    hadc1.Instance = ADC1;
    hadc1.Init.ClockPrescaler = ADC_CLOCK_SYNC_PCLK_DIV4;
    hadc1.Init.Resolution = ADC_RESOLUTION_12B;
    hadc1.Init.ScanConvMode = DISABLE;
    hadc1.Init.ContinuousConvMode = DISABLE;
    hadc1.Init.DiscontinuousConvMode = DISABLE;
    hadc1.Init.ExternalTrigConvEdge = ADC_EXTERNALTRIGCONVEDGE_NONE;
    hadc1.Init.ExternalTrigConv = ADC_SOFTWARE_START;
    hadc1.Init.DataAlign = ADC_DATAALIGN_RIGHT;
    hadc1.Init.NbrOfConversion = 1U;
    hadc1.Init.DMAContinuousRequests = DISABLE;
    hadc1.Init.EOCSelection = ADC_EOC_SINGLE_CONV;

    if (HAL_ADC_Init(&hadc1) != HAL_OK)
        Error_Handler();
}

static void MX_USART2_UART_Init(void)
{
    huart2.Instance = USART2;
    huart2.Init.BaudRate = 115200U;
    huart2.Init.WordLength = UART_WORDLENGTH_8B;
    huart2.Init.StopBits = UART_STOPBITS_1;
    huart2.Init.Parity = UART_PARITY_NONE;
    huart2.Init.Mode = UART_MODE_TX_RX;
    huart2.Init.HwFlowCtl = UART_HWCONTROL_NONE;
    huart2.Init.OverSampling = UART_OVERSAMPLING_16;

    if (HAL_UART_Init(&huart2) != HAL_OK)
        Error_Handler();
}

static void MX_GPIO_Init(void)
{
    GPIO_InitTypeDef GPIO_InitStruct = {0};

    __HAL_RCC_GPIOC_CLK_ENABLE();
    __HAL_RCC_GPIOH_CLK_ENABLE();
    __HAL_RCC_GPIOA_CLK_ENABLE();
    __HAL_RCC_GPIOB_CLK_ENABLE();

    HAL_GPIO_WritePin(GPIOA,
                      LCD_RS_Pin | LCD_D4_Pin | LCD_D5_Pin,
                      GPIO_PIN_RESET);
    HAL_GPIO_WritePin(GPIOB, LCD_D6_Pin, GPIO_PIN_RESET);
    HAL_GPIO_WritePin(GPIOC,
                      LCD_E_Pin | LCD_D7_Pin,
                      GPIO_PIN_RESET);

    GPIO_InitStruct.Pin = LCD_RS_Pin | LCD_D4_Pin | LCD_D5_Pin;
    GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
    GPIO_InitStruct.Pull = GPIO_NOPULL;
    GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
    HAL_GPIO_Init(GPIOA, &GPIO_InitStruct);

    GPIO_InitStruct.Pin = LCD_D6_Pin;
    HAL_GPIO_Init(GPIOB, &GPIO_InitStruct);

    GPIO_InitStruct.Pin = LCD_E_Pin | LCD_D7_Pin;
    HAL_GPIO_Init(GPIOC, &GPIO_InitStruct);

    GPIO_InitStruct.Pin = JOY_SW_Pin;
    GPIO_InitStruct.Mode = GPIO_MODE_INPUT;
    GPIO_InitStruct.Pull = GPIO_PULLUP;
    HAL_GPIO_Init(JOY_SW_GPIO_Port, &GPIO_InitStruct);
}

void Error_Handler(void)
{
    __disable_irq();

    while (1)
    {
    }
}

#ifdef USE_FULL_ASSERT
void assert_failed(uint8_t *file, uint32_t line)
{
    (void)file;
    (void)line;
}
#endif
