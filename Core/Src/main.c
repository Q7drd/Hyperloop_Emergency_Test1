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

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */
#include <stdio.h>
/* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN PTD */

/* USER CODE END PTD */

/* Private define ------------------------------------------------------------*/
/* USER CODE BEGIN PD */
#define TEMPERATURE_LIMIT_C     35.0f
#define RELAY_ACTIVE_STATE GPIO_PIN_RESET
#define TEMPERATURE_RESET_C     33.0f
#define SENSOR_TEST_MODE    0U
/* USER CODE END PD */

/* Private macro -------------------------------------------------------------*/
/* USER CODE BEGIN PM */

/* USER CODE END PM */

/* Private variables ---------------------------------------------------------*/
TIM_HandleTypeDef htim2;

UART_HandleTypeDef huart2;

/* USER CODE BEGIN PV */
volatile float temperature_c = 0.0f;
volatile uint32_t sensor_ok = 0U;
volatile uint32_t relay_command_active = 0U;
volatile uint32_t test_mode_active = SENSOR_TEST_MODE;
volatile uint32_t remote_emergency = 0U;
volatile uint32_t temperature_alarm = 0U;
volatile uint32_t manual_relay_command_active = 0U;
/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
void SystemClock_Config(void);
static void MX_GPIO_Init(void);
static void MX_TIM2_Init(void);
static void MX_USART2_UART_Init(void);
/* USER CODE BEGIN PFP */

/* USER CODE END PFP */

/* Private user code ---------------------------------------------------------*/
/* USER CODE BEGIN 0 */
void delay_us(uint32_t us)
{
	uint32_t start = __HAL_TIM_GET_COUNTER(&htim2);

	while ((uint32_t)(__HAL_TIM_GET_COUNTER(&htim2) - start) < us)
	{
		/* istenen süre dolana kadar beklicek   delay_us(10)*/
	}
}

void DS18B20_LineLow(void)
{
	HAL_GPIO_WritePin(DS18B20_DATA_GPIO_Port,
			          DS18B20_DATA_Pin,
					  GPIO_PIN_RESET);
}

void DS18B20_LineRelease(void)
{
	HAL_GPIO_WritePin(DS18B20_DATA_GPIO_Port,
				      DS18B20_DATA_Pin,
					  GPIO_PIN_SET);
}

uint8_t DS18B20_LineRead(void)
{
	return (HAL_GPIO_ReadPin(DS18B20_DATA_GPIO_Port,
			                 DS18B20_DATA_Pin) == GPIO_PIN_SET)
			? 1U : 0U;
}

uint8_t DS18B20_Reset(void)
{
	uint8_t presence;
	uint32_t primask;

	DS18B20_LineRelease();
	delay_us(500);

	if(DS18B20_LineRead() == 0U)
	{
		return 0U;
	}

	primask = __get_PRIMASK();
	__disable_irq();

	DS18B20_LineLow();
	delay_us(500);

	DS18B20_LineRelease();
	delay_us(70);

	presence = (DS18B20_LineRead() == 0U) ? 1U : 0U;

	__set_PRIMASK(primask);

	delay_us(430);

	if(DS18B20_LineRead() == 0U)
	{
		return 0U;
	}
	return presence;
}

void DS18B20_WriteBit(uint8_t bit)
{
  uint32_t primask = __get_PRIMASK();
  __disable_irq();

  DS18B20_LineLow();

  if (bit != 0U)
  {
    delay_us(6);
    DS18B20_LineRelease();
    delay_us(64);
  }
  else
  {
    delay_us(60);
    DS18B20_LineRelease();
    delay_us(10);
  }

  __set_PRIMASK(primask);
}

void DS18B20_WriteByte(uint8_t data)
{
  for (uint8_t i = 0U; i < 8U; i++)
  {
    DS18B20_WriteBit(data & 0x01U);
    data >>= 1;
  }
}

uint8_t DS18B20_ReadBit(void)
{
  uint8_t bit;
  uint32_t primask = __get_PRIMASK();

  __disable_irq();

  DS18B20_LineLow();
  delay_us(3);

  DS18B20_LineRelease();
  delay_us(7);

  bit = DS18B20_LineRead();

  delay_us(60);

  __set_PRIMASK(primask);

  return bit;
}

uint8_t DS18B20_ReadByte(void)
{
  uint8_t data = 0U;

  for (uint8_t i = 0U; i < 8U; i++)
  {
    data |= (uint8_t)(DS18B20_ReadBit() << i);
  }

  return data;
}

uint8_t DS18B20_CalculateCRC(const uint8_t *data, uint8_t length)
{
  uint8_t crc = 0U;

  for (uint8_t i = 0U; i < length; i++)
  {
    uint8_t current = data[i];

    for (uint8_t bit = 0U; bit < 8U; bit++)
    {
      uint8_t mix = (crc ^ current) & 0x01U;

      crc >>= 1;

      if (mix != 0U)
      {
        crc ^= 0x8CU;
      }

      current >>= 1;
    }
  }

  return crc;
}

uint8_t DS18B20_StartConversion(void)
{

	if (SENSOR_TEST_MODE != 0U)
	{
	  return 1U;
	}

  if (DS18B20_Reset() == 0U)
  {
    return 0U;
  }

  DS18B20_WriteByte(0xCC);
  DS18B20_WriteByte(0x44);

  return 1U;
}

uint8_t DS18B20_ReadResult(float *temperature)
{
  uint8_t scratchpad[9];
  uint8_t all_zero = 1U;
  int16_t raw;

  if (temperature == NULL)
  {
    return 0U;
  }
  if (SENSOR_TEST_MODE != 0U)
  {
    static const float test_values[] =
    {
      25.0f, 36.0f, 34.0f, 33.0f
    };

    static uint8_t test_index = 0U;

    *temperature = test_values[test_index];

    test_index++;
    if (test_index >= 4U)
    {
      test_index = 0U;
    }

    return 1U;
  }
  if (DS18B20_Reset() == 0U)
  {
    return 0U;
  }

  DS18B20_WriteByte(0xCC);
  DS18B20_WriteByte(0xBE);

  for (uint8_t i = 0U; i < 9U; i++)
  {
    scratchpad[i] = DS18B20_ReadByte();

    if (scratchpad[i] != 0U)
    {
      all_zero = 0U;
    }
  }

  if (all_zero != 0U)
  {
    return 0U;
  }

  if (DS18B20_CalculateCRC(scratchpad, 8U) != scratchpad[8])
  {
    return 0U;
  }

  raw = (int16_t)(((uint16_t)scratchpad[1] << 8)
                 | scratchpad[0]);

  switch (scratchpad[4] & 0x60U)
  {
    case 0x00U:
      raw = (int16_t)(raw & ~7);
      break;

    case 0x20U:
      raw = (int16_t)(raw & ~3);
      break;

    case 0x40U:
      raw = (int16_t)(raw & ~1);
      break;

    default:
      break;
  }

  float value = (float)raw / 16.0f;

  if ((value < -55.0f) || (value > 125.0f))
  {
    return 0U;
  }

  *temperature = value;
  return 1U;
}

void Emergency_RelaySet(uint8_t active)
{
  GPIO_PinState state;

  if (active != 0U)
  {
    state = RELAY_ACTIVE_STATE;
  }
  else
  {
    state = (RELAY_ACTIVE_STATE == GPIO_PIN_SET)
            ? GPIO_PIN_RESET
            : GPIO_PIN_SET;
  }

  HAL_GPIO_WritePin(EMERGENCY_RELAY_GPIO_Port,
                    EMERGENCY_RELAY_Pin,
                    state);
  relay_command_active = (active != 0U) ? 1U : 0U;

}

void Manual_RelaySet(uint8_t active)
{
  GPIO_PinState state;

  state = (active != 0U)
          ? GPIO_PIN_RESET
          : GPIO_PIN_SET;

  HAL_GPIO_WritePin(MANUEL_RELAY_GPIO_Port,
                    MANUEL_RELAY_Pin,
                    state);

  manual_relay_command_active =
      (active != 0U) ? 1U : 0U;
}

void Emergency_Update(void)
{
  uint8_t temperature_active =
      (temperature_alarm != 0U) ||
      (sensor_ok == 0U);

  Emergency_RelaySet(temperature_active);

  Manual_RelaySet(
      (remote_emergency != 0U) ? 1U : 0U);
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
  MX_TIM2_Init();
  MX_USART2_UART_Init();
  /* USER CODE BEGIN 2 */
  if (HAL_TIM_Base_Start(&htim2) != HAL_OK)
  {
    Error_Handler();
  }
  Emergency_RelaySet(0U);
  Manual_RelaySet(0U);

  uint8_t conversion_pending = 0U;
  uint32_t conversion_started_at = 0U;
  uint32_t next_attempt_at = HAL_GetTick();
  uint32_t led_changed_at = HAL_GetTick();
  /* USER CODE END 2 */

  /* Infinite loop */
  /* USER CODE BEGIN WHILE */
  while (1)
  {
    /* USER CODE END WHILE */

    /* USER CODE BEGIN 3 */
    uint32_t now = HAL_GetTick();

    remote_emergency =
        (HAL_GPIO_ReadPin(REMOTE_EMERGENCY_GPIO_Port,
                          REMOTE_EMERGENCY_Pin) == GPIO_PIN_SET)
        ? 1U : 0U;

    Emergency_Update();

    if ((uint32_t)(now - led_changed_at) >= 500U)
    {
      led_changed_at = now;
      HAL_GPIO_TogglePin(GPIOD, GPIO_PIN_12);
    }

    if (conversion_pending == 0U)
    {
      if ((uint32_t)(now - next_attempt_at) >= 100U)
      {
        if (DS18B20_StartConversion() == 1U)
        {
          conversion_started_at = HAL_GetTick();
          conversion_pending = 1U;
        }
        else
        {
        	sensor_ok = 0U;

        	Emergency_Update();

        	char message[160];

        	int length = snprintf(message, sizeof(message),
        	    "TEMP_mC=NA;SENSOR=ERROR;"
        	    "TEMP_ALARM=%u;REMOTE=%u;TEMP_RELAY=%u;MANUAL_RELAY=%u\r\n",
        	    (unsigned int)temperature_alarm,
        	    (unsigned int)remote_emergency,
        	    (unsigned int)relay_command_active,
        	    (unsigned int)manual_relay_command_active);

        	if ((length > 0) && (length < (int)sizeof(message)))
        	{
        	  HAL_UART_Transmit(&huart2,
        	                    (uint8_t *)message,
        	                    (uint16_t)length,
        	                    100);
        	}
        	next_attempt_at = HAL_GetTick();


        }
      }
    }
    else if ((uint32_t)(now - conversion_started_at) >= 800U)
    {
      float temperature;
      char message[160];
      int length;

      if (DS18B20_ReadResult(&temperature) == 1U)
      {
    	  temperature_c = temperature;
    	  sensor_ok = 1U;

    	  if (temperature > TEMPERATURE_LIMIT_C)
    	  {
    	    temperature_alarm = 1U;
    	  }
    	  else if (temperature <= TEMPERATURE_RESET_C)
    	  {
    	    temperature_alarm = 0U;
    	  }

    	  Emergency_Update();

        int32_t temperature_mc =
            (int32_t)(temperature * 1000.0f);

        length = snprintf(message, sizeof(message),
            "MODE=%s;TEMP_mC=%ld;SENSOR=OK;"
            "TEMP_ALARM=%u;REMOTE=%u;TEMP_RELAY=%u;MANUAL_RELAY=%u\r\n",
            (SENSOR_TEST_MODE != 0U) ? "TEST" : "REAL",
            (long)temperature_mc,
            (unsigned int)temperature_alarm,
            (unsigned int)remote_emergency,
            (unsigned int)relay_command_active,
            (unsigned int)manual_relay_command_active);

      }
      else
      {
        sensor_ok = 0U;
        Emergency_Update();

        length = snprintf(message, sizeof(message),
            "TEMP_mC=NA;SENSOR=ERROR;"
            "TEMP_ALARM=%u;REMOTE=%u;TEMP_RELAY=%u;MANUAL_RELAY=%u\r\n",
            (unsigned int)temperature_alarm,
            (unsigned int)remote_emergency,
            (unsigned int)relay_command_active,
            (unsigned int)manual_relay_command_active);
      }

      if ((length > 0) && (length < (int)sizeof(message)))
      {
        HAL_UART_Transmit(&huart2,
                          (uint8_t *)message,
                          (uint16_t)length,
                          100);
      }

      conversion_pending = 0U;
      next_attempt_at = HAL_GetTick();
    }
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
  RCC_OscInitStruct.OscillatorType = RCC_OSCILLATORTYPE_HSI;
  RCC_OscInitStruct.HSIState = RCC_HSI_ON;
  RCC_OscInitStruct.HSICalibrationValue = RCC_HSICALIBRATION_DEFAULT;
  RCC_OscInitStruct.PLL.PLLState = RCC_PLL_NONE;
  if (HAL_RCC_OscConfig(&RCC_OscInitStruct) != HAL_OK)
  {
    Error_Handler();
  }

  /** Initializes the CPU, AHB and APB buses clocks
  */
  RCC_ClkInitStruct.ClockType = RCC_CLOCKTYPE_HCLK|RCC_CLOCKTYPE_SYSCLK
                              |RCC_CLOCKTYPE_PCLK1|RCC_CLOCKTYPE_PCLK2;
  RCC_ClkInitStruct.SYSCLKSource = RCC_SYSCLKSOURCE_HSI;
  RCC_ClkInitStruct.AHBCLKDivider = RCC_SYSCLK_DIV1;
  RCC_ClkInitStruct.APB1CLKDivider = RCC_HCLK_DIV1;
  RCC_ClkInitStruct.APB2CLKDivider = RCC_HCLK_DIV1;

  if (HAL_RCC_ClockConfig(&RCC_ClkInitStruct, FLASH_LATENCY_0) != HAL_OK)
  {
    Error_Handler();
  }
}

/**
  * @brief TIM2 Initialization Function
  * @param None
  * @retval None
  */
static void MX_TIM2_Init(void)
{

  /* USER CODE BEGIN TIM2_Init 0 */

  /* USER CODE END TIM2_Init 0 */

  TIM_ClockConfigTypeDef sClockSourceConfig = {0};
  TIM_MasterConfigTypeDef sMasterConfig = {0};

  /* USER CODE BEGIN TIM2_Init 1 */

  /* USER CODE END TIM2_Init 1 */
  htim2.Instance = TIM2;
  htim2.Init.Prescaler = 15;
  htim2.Init.CounterMode = TIM_COUNTERMODE_UP;
  htim2.Init.Period = 4294967295;
  htim2.Init.ClockDivision = TIM_CLOCKDIVISION_DIV1;
  htim2.Init.AutoReloadPreload = TIM_AUTORELOAD_PRELOAD_DISABLE;
  if (HAL_TIM_Base_Init(&htim2) != HAL_OK)
  {
    Error_Handler();
  }
  sClockSourceConfig.ClockSource = TIM_CLOCKSOURCE_INTERNAL;
  if (HAL_TIM_ConfigClockSource(&htim2, &sClockSourceConfig) != HAL_OK)
  {
    Error_Handler();
  }
  sMasterConfig.MasterOutputTrigger = TIM_TRGO_RESET;
  sMasterConfig.MasterSlaveMode = TIM_MASTERSLAVEMODE_DISABLE;
  if (HAL_TIMEx_MasterConfigSynchronization(&htim2, &sMasterConfig) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN TIM2_Init 2 */

  /* USER CODE END TIM2_Init 2 */

}

/**
  * @brief USART2 Initialization Function
  * @param None
  * @retval None
  */
static void MX_USART2_UART_Init(void)
{

  /* USER CODE BEGIN USART2_Init 0 */

  /* USER CODE END USART2_Init 0 */

  /* USER CODE BEGIN USART2_Init 1 */

  /* USER CODE END USART2_Init 1 */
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
  /* USER CODE BEGIN USART2_Init 2 */

  /* USER CODE END USART2_Init 2 */

}

/**
  * @brief GPIO Initialization Function
  * @param None
  * @retval None
  */
static void MX_GPIO_Init(void)
{
  GPIO_InitTypeDef GPIO_InitStruct = {0};
  /* USER CODE BEGIN MX_GPIO_Init_1 */

  /* USER CODE END MX_GPIO_Init_1 */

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
  HAL_GPIO_WritePin(DS18B20_DATA_GPIO_Port, DS18B20_DATA_Pin, GPIO_PIN_SET);

  /*Configure GPIO pin Output Level */
  HAL_GPIO_WritePin(GPIOD, MANUEL_RELAY_Pin|EMERGENCY_RELAY_Pin, GPIO_PIN_SET);

  /*Configure GPIO pin Output Level */
  HAL_GPIO_WritePin(GPIOD, LD4_Pin|LD3_Pin|LD5_Pin|LD6_Pin
                          |Audio_RST_Pin, GPIO_PIN_RESET);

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
  GPIO_InitStruct.Mode = GPIO_MODE_IT_RISING;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  HAL_GPIO_Init(B1_GPIO_Port, &GPIO_InitStruct);

  /*Configure GPIO pin : I2S3_WS_Pin */
  GPIO_InitStruct.Pin = I2S3_WS_Pin;
  GPIO_InitStruct.Mode = GPIO_MODE_AF_PP;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
  GPIO_InitStruct.Alternate = GPIO_AF6_SPI3;
  HAL_GPIO_Init(I2S3_WS_GPIO_Port, &GPIO_InitStruct);

  /*Configure GPIO pins : SPI1_SCK_Pin SPI1_MISO_Pin SPI1_MOSI_Pin */
  GPIO_InitStruct.Pin = SPI1_SCK_Pin|SPI1_MISO_Pin|SPI1_MOSI_Pin;
  GPIO_InitStruct.Mode = GPIO_MODE_AF_PP;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
  GPIO_InitStruct.Alternate = GPIO_AF5_SPI1;
  HAL_GPIO_Init(GPIOA, &GPIO_InitStruct);

  /*Configure GPIO pin : DS18B20_DATA_Pin */
  GPIO_InitStruct.Pin = DS18B20_DATA_Pin;
  GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_OD;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
  HAL_GPIO_Init(DS18B20_DATA_GPIO_Port, &GPIO_InitStruct);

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

  /*Configure GPIO pin : REMOTE_EMERGENCY_Pin */
  GPIO_InitStruct.Pin = REMOTE_EMERGENCY_Pin;
  GPIO_InitStruct.Mode = GPIO_MODE_INPUT;
  GPIO_InitStruct.Pull = GPIO_PULLDOWN;
  HAL_GPIO_Init(REMOTE_EMERGENCY_GPIO_Port, &GPIO_InitStruct);

  /*Configure GPIO pins : MANUEL_RELAY_Pin LD4_Pin LD3_Pin LD5_Pin
                           LD6_Pin EMERGENCY_RELAY_Pin Audio_RST_Pin */
  GPIO_InitStruct.Pin = MANUEL_RELAY_Pin|LD4_Pin|LD3_Pin|LD5_Pin
                          |LD6_Pin|EMERGENCY_RELAY_Pin|Audio_RST_Pin;
  GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
  HAL_GPIO_Init(GPIOD, &GPIO_InitStruct);

  /*Configure GPIO pins : I2S3_MCK_Pin I2S3_SCK_Pin I2S3_SD_Pin */
  GPIO_InitStruct.Pin = I2S3_MCK_Pin|I2S3_SCK_Pin|I2S3_SD_Pin;
  GPIO_InitStruct.Mode = GPIO_MODE_AF_PP;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
  GPIO_InitStruct.Alternate = GPIO_AF6_SPI3;
  HAL_GPIO_Init(GPIOC, &GPIO_InitStruct);

  /*Configure GPIO pin : VBUS_FS_Pin */
  GPIO_InitStruct.Pin = VBUS_FS_Pin;
  GPIO_InitStruct.Mode = GPIO_MODE_INPUT;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  HAL_GPIO_Init(VBUS_FS_GPIO_Port, &GPIO_InitStruct);

  /*Configure GPIO pins : OTG_FS_ID_Pin OTG_FS_DM_Pin OTG_FS_DP_Pin */
  GPIO_InitStruct.Pin = OTG_FS_ID_Pin|OTG_FS_DM_Pin|OTG_FS_DP_Pin;
  GPIO_InitStruct.Mode = GPIO_MODE_AF_PP;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
  GPIO_InitStruct.Alternate = GPIO_AF10_OTG_FS;
  HAL_GPIO_Init(GPIOA, &GPIO_InitStruct);

  /*Configure GPIO pin : OTG_FS_OverCurrent_Pin */
  GPIO_InitStruct.Pin = OTG_FS_OverCurrent_Pin;
  GPIO_InitStruct.Mode = GPIO_MODE_INPUT;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  HAL_GPIO_Init(OTG_FS_OverCurrent_GPIO_Port, &GPIO_InitStruct);

  /*Configure GPIO pins : Audio_SCL_Pin Audio_SDA_Pin */
  GPIO_InitStruct.Pin = Audio_SCL_Pin|Audio_SDA_Pin;
  GPIO_InitStruct.Mode = GPIO_MODE_AF_OD;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
  GPIO_InitStruct.Alternate = GPIO_AF4_I2C1;
  HAL_GPIO_Init(GPIOB, &GPIO_InitStruct);

  /*Configure GPIO pin : MEMS_INT2_Pin */
  GPIO_InitStruct.Pin = MEMS_INT2_Pin;
  GPIO_InitStruct.Mode = GPIO_MODE_EVT_RISING;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  HAL_GPIO_Init(MEMS_INT2_GPIO_Port, &GPIO_InitStruct);

  /* USER CODE BEGIN MX_GPIO_Init_2 */

  /* USER CODE END MX_GPIO_Init_2 */
}

/* USER CODE BEGIN 4 */

/* USER CODE END 4 */

/**
  * @brief  This function is executed in case of error occurrence.
  * @retval None
  */
void Error_Handler(void)
{
  /* USER CODE BEGIN Error_Handler_Debug */
  /* User can add his own implementation to report the HAL error return state */
  __disable_irq();
  while (1)
  {
  }
  /* USER CODE END Error_Handler_Debug */
}

#ifdef  USE_FULL_ASSERT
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
