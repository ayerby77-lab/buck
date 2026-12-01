/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file           : main.c
  * @brief          : Main program body
  ******************************************************************************
  * @attention
  *
  * Copyright (c) 2025 STMicroelectronics.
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
#include "adc.h"
#include "dma.h"
#include "i2c.h"
#include "tim.h"
#include "usart.h"
#include "gpio.h"

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */
#include <stdio.h>
#include <string.h>
#include "oled.h"
#include "kalman.h"
/* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN PTD */
/* 定义系统参数 */
#define ADC_REF           3.3f     // ADC参考电压
#define ADC_RESOLUTION    4096.0f  // 12位ADC
#define CURRENT_SENSE_GAIN 50.0f   // 电流检测增益
#define RESISTOR_VALUE    0.01f     // 电阻值为1mΩ

/* 工作模式定义 */
typedef enum {
    MODE_STANDBY = 0,  // 待机模式
    MODE_CV = 1,       // 恒压模式
    MODE_CC = 2        // 恒流模式
} WorkMode_t;

/* 异常类型定义 */
typedef enum {
    FAULT_NONE = 0,
    FAULT_SHORT_CIRCUIT = 1,  // 短路故障
    FAULT_OPEN_CIRCUIT = 2,   // 开路故障
    FAULT_OVER_CURRENT = 3,   // 过流故障
    FAULT_OVER_VOLTAGE = 4    // 过压故障
} FaultType_t;

/* USER CODE END PTD */

/* Private define ------------------------------------------------------------*/
/* USER CODE BEGIN PD */

/* USER CODE END PD */

/* Private macro -------------------------------------------------------------*/
/* USER CODE BEGIN PM */

/* USER CODE END PM */

/* Private variables ---------------------------------------------------------*/

/* USER CODE BEGIN PV */

/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
void SystemClock_Config(void);
/* USER CODE BEGIN PFP */
uint16_t ADC_VALUE[2]; // Array to store ADC values for voltage and current

/* PID参数 */
typedef struct {
    float Kp;           // 比例系数
    float Ki;           // 积分系数
    float Kd;           // 微分系数
    float setpoint;     // 设定值
    float integral;     // 积分项
    float prev_error;   // 上一次误差
    float output_min;   // 输出最小值
    float output_max;   // 输出最大值
} PIDController;

PIDController voltage_pid;
PIDController current_pid;

uint16_t adc_voltage_value = 0;
uint16_t adc_current_value = 0;
float current_voltage = 0.0f;
float current_current = 0.0f;
float pid_output = 0.0f;
uint16_t pwm_duty_cycle = 0;

/* 设定值 */
float target_voltage = 24.0f;  // 目标电压 1~24V
float target_current = 3.0f;   // 目标电流 0.1~3.3A
float max_voltage = 24.0f;     // 最大输出电压
float max_current = 3.3f;      // 最大输出电流

/* 工作模式和状态 */
WorkMode_t work_mode = MODE_STANDBY;  // 当前工作模式
WorkMode_t output_mode = MODE_CV;     // 输出模式(CV/CC)
uint8_t setting_mode = 0;             // 设置模式: 0=电压设置, 1=电流设置

/* 按键和显示 */
uint8_t BUTTON = 0;
uint32_t last_oled_update = 0;
float display_voltage = 0.0f;
float display_current = 0.0f;
uint32_t last_led_toggle = 0;

/* 故障保护 */
FaultType_t current_fault = FAULT_NONE;
uint32_t fault_count[5] = {0};  // 各类故障计数
uint32_t fault_detect_time = 0;
uint8_t fault_recovery_flag = 0;

/* USER CODE END PFP */

/* Private user code ---------------------------------------------------------*/
/* USER CODE BEGIN 0 */
void PID_Init(PIDController *pid, float kp, float ki, float kd,
              float min, float max, float setpoint);
float PID_Compute(PIDController *pid, float current_value);
void Update_ADC_Values(void);
void Update_PWM_DutyCycle(float duty_cycle_percent);
void Fault_Detection(void);
void Fault_Recovery(void);
void Mode_Switch_Logic(void);
void Button_Handler(void);
void OLED_Display_Update(void);


void HAL_ADC_ConvCpltCallback(ADC_HandleTypeDef* hadc)
{
    if (hadc->Instance == ADC1) {
        // Read the ADC values
        adc_voltage_value = ADC_VALUE[0]; // Voltage value from ADC channel 0
        adc_current_value = ADC_VALUE[1]; // Current value from ADC channel 1
    }
}

void HAL_GPIO_EXTI_Callback(uint16_t GPIO_Pin)
{
    static uint32_t last_press_time[4] = {0};
    uint32_t current_time = HAL_GetTick();

    if(GPIO_Pin==KEY1_Pin && (current_time - last_press_time[0] > 200)) {
        BUTTON=1;
        last_press_time[0] = current_time;
    }
    if(GPIO_Pin==KEY2_Pin && (current_time - last_press_time[1] > 200)) {
        BUTTON=2;
        last_press_time[1] = current_time;
    }
    if(GPIO_Pin==KEY3_Pin && (current_time - last_press_time[2] > 200)) {
        BUTTON=3;
        last_press_time[2] = current_time;
    }
    if(GPIO_Pin==KEY4_Pin && (current_time - last_press_time[3] > 200)) {
        BUTTON=4;
        last_press_time[3] = current_time;
    }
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
  MX_DMA_Init();
  MX_ADC1_Init();
  MX_TIM1_Init();
  MX_USART1_UART_Init();
  MX_I2C2_Init();
  /* USER CODE BEGIN 2 */
  HAL_TIM_PWM_Start(&htim1, TIM_CHANNEL_1);
  TIM1->CCR1 = 0;

  PID_Init(&voltage_pid, 1.5f, 1.0f, 0.15f, 0.0f, 90.0f, target_voltage);
  PID_Init(&current_pid, 8.0f, 5.0f, 0.1f, 0.0f, 85.0f, target_current);

  char msg[] = "Power Supply Init\r\n";
  HAL_UART_Transmit(&huart1, (uint8_t*)msg, sizeof(msg)-1, 1000);

  HAL_GPIO_WritePin(SD_GPIO_Port, SD_Pin, GPIO_PIN_RESET);
  OLED_Init();
  OLED_Clear();

  // LED测试：快速闪烁5次，验证LED硬件是否正常
  for(int i=0; i<5; i++) {
      HAL_GPIO_WritePin(LED_GPIO_Port, LED_Pin, GPIO_PIN_SET);   // 高电平
      HAL_Delay(200);
      HAL_GPIO_WritePin(LED_GPIO_Port, LED_Pin, GPIO_PIN_RESET); // 低电平
      HAL_Delay(200);
  }

  /* USER CODE END 2 */

  /* Infinite loop */
  /* USER CODE BEGIN WHILE */
  while (1)
  {
    /* USER CODE END WHILE */

    /* USER CODE BEGIN 3 */
      Button_Handler();

      HAL_ADC_Start_DMA(&hadc1, (uint32_t *)&ADC_VALUE, 2);
      Update_ADC_Values();

      display_voltage = display_voltage * 0.8f + current_voltage * 0.2f;
      display_current = display_current * 0.8f + current_current * 0.2f;

      if(HAL_GetTick() - last_oled_update >= 200) {
          last_oled_update = HAL_GetTick();
          OLED_Display_Update();
      }

      if(HAL_GetTick() - last_led_toggle >= 500) {
          last_led_toggle = HAL_GetTick();
          HAL_GPIO_TogglePin(LED_GPIO_Port, LED_Pin);
      }

      if(work_mode == MODE_STANDBY) {
          HAL_GPIO_WritePin(SD_GPIO_Port, SD_Pin, GPIO_PIN_RESET);
          TIM1->CCR1 = 0;
          HAL_Delay(10);
          continue;
      }

      Fault_Detection();

      if(current_fault != FAULT_NONE) {
          Fault_Recovery();
          HAL_Delay(10);
          continue;
      }

      Mode_Switch_Logic();

      if(output_mode == MODE_CV) {
          voltage_pid.setpoint = target_voltage;
          pid_output = PID_Compute(&voltage_pid, current_voltage);
      }
      else if(output_mode == MODE_CC) {
          current_pid.setpoint = target_current;
          pid_output = PID_Compute(&current_pid, current_current);
      }

      if(pid_output < 0) pid_output = 0;
      Update_PWM_DutyCycle(pid_output);

      HAL_GPIO_WritePin(SD_GPIO_Port, SD_Pin, GPIO_PIN_SET);

      printf("%d,%d,%.2f,%.2f,%.2f,%d,%d\r\n",
             ADC_VALUE[0], ADC_VALUE[1], current_voltage,
             current_current, pid_output, output_mode, current_fault);

      HAL_Delay(1);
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
  RCC_PeriphCLKInitTypeDef PeriphClkInit = {0};

  /** Initializes the RCC Oscillators according to the specified parameters
  * in the RCC_OscInitTypeDef structure.
  */
  RCC_OscInitStruct.OscillatorType = RCC_OSCILLATORTYPE_HSI;
  RCC_OscInitStruct.HSIState = RCC_HSI_ON;
  RCC_OscInitStruct.HSICalibrationValue = RCC_HSICALIBRATION_DEFAULT;
  RCC_OscInitStruct.PLL.PLLState = RCC_PLL_ON;
  RCC_OscInitStruct.PLL.PLLSource = RCC_PLLSOURCE_HSI_DIV2;
  RCC_OscInitStruct.PLL.PLLMUL = RCC_PLL_MUL16;
  if (HAL_RCC_OscConfig(&RCC_OscInitStruct) != HAL_OK)
  {
    Error_Handler();
  }

  /** Initializes the CPU, AHB and APB buses clocks
  */
  RCC_ClkInitStruct.ClockType = RCC_CLOCKTYPE_HCLK|RCC_CLOCKTYPE_SYSCLK
                              |RCC_CLOCKTYPE_PCLK1|RCC_CLOCKTYPE_PCLK2;
  RCC_ClkInitStruct.SYSCLKSource = RCC_SYSCLKSOURCE_PLLCLK;
  RCC_ClkInitStruct.AHBCLKDivider = RCC_SYSCLK_DIV1;
  RCC_ClkInitStruct.APB1CLKDivider = RCC_HCLK_DIV2;
  RCC_ClkInitStruct.APB2CLKDivider = RCC_HCLK_DIV1;

  if (HAL_RCC_ClockConfig(&RCC_ClkInitStruct, FLASH_LATENCY_2) != HAL_OK)
  {
    Error_Handler();
  }
  PeriphClkInit.PeriphClockSelection = RCC_PERIPHCLK_ADC;
  PeriphClkInit.AdcClockSelection = RCC_ADCPCLK2_DIV6;
  if (HAL_RCCEx_PeriphCLKConfig(&PeriphClkInit) != HAL_OK)
  {
    Error_Handler();
  }
}

/* USER CODE BEGIN 4 */
/* PID控制器初始化 */
void PID_Init(PIDController *pid, float kp, float ki, float kd,
              float min, float max, float setpoint)
{
    pid->Kp = kp;
    pid->Ki = ki;
    pid->Kd = kd;
    pid->setpoint = setpoint;
    pid->integral = 0.0f;
    pid->prev_error = 0.0f;
    pid->output_min = min;
    pid->output_max = max;
}

/* PID计算 */
float PID_Compute(PIDController *pid, float current_value)
{
    float error = pid->setpoint - current_value;
    float derivative = error - pid->prev_error;

    /* 积分项累加 */
    pid->integral += error;

    /* 积分限幅，防止积分饱和 */
    if (pid->integral * pid->Ki > pid->output_max)
        pid->integral = pid->output_max / pid->Ki;
    else if (pid->integral * pid->Ki < pid->output_min)
        pid->integral = pid->output_min / pid->Ki;

    /* PID输出计算 */
    float output = pid->Kp * error + pid->Ki * pid->integral + pid->Kd * derivative;

    /* 输出限幅 */
    if (output > pid->output_max)
        output = pid->output_max;
    else if (output < pid->output_min)
        output = pid->output_min;

    /* 保存当前误差用于下次计算 */
    pid->prev_error = error;

    return output;
}

/* 更新ADC采样值 */
void Update_ADC_Values(void)
{
    /* 计算实际电压值 (V) - 使用卡尔曼滤波 */
    //current_voltage = (adc_voltage_value * ADC_REF / ADC_RESOLUTION) ;3.3/4096*332/277
    current_voltage = kalman_filter1(adc_voltage_value * 0.00824); // 线性拟合公式，假设电压传感器输出为0.008018V对应ADC值0
    //y=9.9519x+0.647

    /* 计算实际电流值 (A) - 使用卡尔曼滤波 */
    //current_current = (adc_current_value * ADC_REF / ADC_RESOLUTION) / CURRENT_SENSE_GAIN/ RESISTOR_VALUE;
    //0.001611328125
    current_current = kalman_filter2(adc_current_value * 0.000425); // 线性拟合公式，使用卡尔曼滤波
    //y=1.0545x+0.0748
}

/* 更新PWM占空比 */
void Update_PWM_DutyCycle(float duty_cycle_percent)
{
    /* 将百分比转换为实际占空比值 */
    pwm_duty_cycle = (uint16_t)((duty_cycle_percent / 100.0f) * 3200);//

    /* 更新PWM占空比 */
    __HAL_TIM_SET_COMPARE(&htim1, TIM_CHANNEL_1, pwm_duty_cycle);
}

/* 按键处理函数 */
void Button_Handler(void)
{
    if(BUTTON == 0) return;

    switch(BUTTON) {
        case 1:
            if(work_mode == MODE_STANDBY) {
                work_mode = MODE_CV;
            } else {
                work_mode = MODE_STANDBY;
            }
            break;

        case 2:
            if(setting_mode == 0) {
                target_voltage += 0.1f;
                if(target_voltage > max_voltage) target_voltage = max_voltage;
            } else {
                target_current += 0.1f;
                if(target_current > max_current) target_current = max_current;
            }
            break;

        case 3:
            if(setting_mode == 0) {
                target_voltage -= 0.1f;
                if(target_voltage < 1.0f) target_voltage = 1.0f;
            } else {
                target_current -= 0.1f;
                if(target_current < 0.1f) target_current = 0.1f;
            }
            break;

        case 4:
            setting_mode = !setting_mode;
            break;
    }

    BUTTON = 0;
}

/* CV/CC模式自动切换逻辑 */
void Mode_Switch_Logic(void)
{
    static uint32_t mode_stable_time = 0;

    if(work_mode != MODE_CV && work_mode != MODE_CC) return;

    if(current_current >= (target_current - 0.05f)) {
        if(HAL_GetTick() - mode_stable_time > 100) {
            output_mode = MODE_CC;
        }
    } else if(current_voltage >= (target_voltage - 0.2f)) {
        if(HAL_GetTick() - mode_stable_time > 100) {
            output_mode = MODE_CV;
        }
    } else {
        mode_stable_time = HAL_GetTick();
    }
}

/* 故障检测 */
void Fault_Detection(void)
{
    if(current_fault != FAULT_NONE) return;

    if(current_current > 3.5f) {
        current_fault = FAULT_SHORT_CIRCUIT;
        fault_count[FAULT_SHORT_CIRCUIT]++;
        fault_detect_time = HAL_GetTick();
        HAL_GPIO_WritePin(SD_GPIO_Port, SD_Pin, GPIO_PIN_RESET);
        TIM1->CCR1 = 0;
        return;
    }

    if(work_mode != MODE_STANDBY && current_voltage > 26.0f) {
        current_fault = FAULT_OVER_VOLTAGE;
        fault_count[FAULT_OVER_VOLTAGE]++;
        fault_detect_time = HAL_GetTick();
        HAL_GPIO_WritePin(SD_GPIO_Port, SD_Pin, GPIO_PIN_RESET);
        TIM1->CCR1 = 0;
        return;
    }

    if(output_mode == MODE_CC && current_voltage < 0.5f && current_current < 0.05f) {
        if(HAL_GetTick() - fault_detect_time > 500) {
            current_fault = FAULT_OPEN_CIRCUIT;
            fault_count[FAULT_OPEN_CIRCUIT]++;
            fault_detect_time = HAL_GetTick();
            HAL_GPIO_WritePin(SD_GPIO_Port, SD_Pin, GPIO_PIN_RESET);
            TIM1->CCR1 = 0;
        }
    } else {
        fault_detect_time = HAL_GetTick();
    }
}

/* 故障恢复 */
void Fault_Recovery(void)
{
    if(HAL_GetTick() - fault_detect_time < 1000) {
        return;
    }

    HAL_ADC_Start_DMA(&hadc1, (uint32_t *)&ADC_VALUE, 2);
    Update_ADC_Values();

    if(current_fault == FAULT_SHORT_CIRCUIT) {
        if(current_current < 0.5f) {
            current_fault = FAULT_NONE;
            voltage_pid.integral = 0;
            current_pid.integral = 0;
            fault_recovery_flag = 1;
        }
    }
    else if(current_fault == FAULT_OPEN_CIRCUIT) {
        if(current_current > 0.1f || current_voltage > 1.0f) {
            current_fault = FAULT_NONE;
            voltage_pid.integral = 0;
            current_pid.integral = 0;
            fault_recovery_flag = 1;
        }
    }
    else if(current_fault == FAULT_OVER_VOLTAGE) {
        if(current_voltage < 25.0f) {
            current_fault = FAULT_NONE;
            voltage_pid.integral = 0;
            current_pid.integral = 0;
            fault_recovery_flag = 1;
        }
    }
}

/* OLED显示更新 */
void OLED_Display_Update(void)
{
    OLED_Clear();

    if(work_mode == MODE_STANDBY) {
        OLED_ShowString(1, 1, "Mode:STANDBY", 8);
    } else {
        if(output_mode == MODE_CV) {
            OLED_ShowString(1, 1, "Mode:CV", 8);
        } else {
            OLED_ShowString(1, 1, "Mode:CC", 8);
        }
    }

    if(setting_mode == 0) {
        OLED_ShowString(1, 2, "SET V:", 8);
        OLED_ShowFloat(50, 2, target_voltage, 2);
    } else {
        OLED_ShowString(1, 2, "SET I:", 8);
        OLED_ShowFloat(50, 2, target_current, 2);
    }

    OLED_ShowString(1, 3, "Vo:", 8);
    OLED_ShowFloat(30, 3, display_voltage, 2);
    OLED_ShowString(70, 3, "V", 8);

    OLED_ShowString(1, 4, "Io:", 8);
    OLED_ShowFloat(30, 4, display_current, 2);
    OLED_ShowString(70, 4, "A", 8);

    if(current_fault != FAULT_NONE) {
        OLED_ShowString(1, 5, "FAULT:", 8);
        switch(current_fault) {
            case FAULT_SHORT_CIRCUIT:
                OLED_ShowString(50, 5, "SHORT", 8);
                break;
            case FAULT_OPEN_CIRCUIT:
                OLED_ShowString(50, 5, "OPEN", 8);
                break;
            case FAULT_OVER_VOLTAGE:
                OLED_ShowString(50, 5, "OV", 8);
                break;
            case FAULT_OVER_CURRENT:
                OLED_ShowString(50, 5, "OC", 8);
                break;
            default:
                break;
        }

        OLED_ShowString(1, 6, "CNT:", 8);
        char cnt_str[8];
        sprintf(cnt_str, "%lu", fault_count[current_fault]);
        OLED_ShowString(40, 6, cnt_str, 8);
    }
}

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
