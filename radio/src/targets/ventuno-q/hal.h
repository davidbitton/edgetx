/*
 * Copyright (C) EdgeTX
 *
 * Based on code named
 *   opentx - https://github.com/opentx/opentx
 *   th9x - http://code.google.com/p/th9x
 *   er9x - http://code.google.com/p/er9x
 *   gruvin9x - http://code.google.com/p/gruvin9x
 *
 * License GPLv2: http://www.gnu.org/licenses/gpl-2.0.html
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License version 2 as
 * published by the Free Software Foundation.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 */

#pragma once

#include "hal_settings.h"

#define CPU_FREQ                250000000
#define PERI1_FREQUENCY         250000000
#define PERI2_FREQUENCY         250000000
#define TIMER_MULT_APB1         1
#define TIMER_MULT_APB2         1

#define ADC_VREF_PREC2          330

/* UNO analog header A0-A5 on the H5F5. */
#define VENTUNO_ADC_A0_GPIO     GPIO_PIN(GPIOA, 4)  /* PA4 DAC0, not simultaneous ADC+DAC */
#define VENTUNO_ADC_A1_GPIO     GPIO_PIN(GPIOA, 5)  /* PA5 DAC1 */
#define VENTUNO_ADC_A2_GPIO     GPIO_PIN(GPIOE, 12)
#define VENTUNO_ADC_A3_GPIO     GPIO_PIN(GPIOE, 13)
#define VENTUNO_ADC_A4_GPIO     GPIO_PIN(GPIOE, 14)
#define VENTUNO_ADC_A5_GPIO     GPIO_PIN(GPIOE, 15)

/* PWM-capable UNO pins. */
#define VENTUNO_PWM_D3_GPIO     GPIO_PIN(GPIOB, 1)
#define VENTUNO_PWM_D5_GPIO     GPIO_PIN(GPIOB, 5)
#define VENTUNO_PWM_D6_GPIO     GPIO_PIN(GPIOB, 2)
#define VENTUNO_PWM_D9_GPIO     GPIO_PIN(GPIOB, 7)
#define VENTUNO_PWM_D10_GPIO    GPIO_PIN(GPIOB, 12)
#define VENTUNO_PWM_D11_GPIO    GPIO_PIN(GPIOB, 15)

#define VENTUNO_SPI_CS_GPIO     GPIO_PIN(GPIOB, 12)
#define VENTUNO_SPI_MOSI_GPIO   GPIO_PIN(GPIOB, 15)
#define VENTUNO_SPI_MISO_GPIO   GPIO_PIN(GPIOB, 14)
#define VENTUNO_SPI_SCK_GPIO    GPIO_PIN(GPIOB, 13)

#define VENTUNO_I2C_SDA_GPIO    GPIO_PIN(GPIOH, 12) /* D20 */
#define VENTUNO_I2C_SCL_GPIO    GPIO_PIN(GPIOH, 11) /* D21 */

#define VENTUNO_CAN_TX_GPIO     GPIO_PIN(GPIOB, 6)  /* D4 */
#define VENTUNO_CAN_RX_GPIO     GPIO_PIN(GPIOB, 5)  /* D5 */

#define VENTUNO_USART3_TX_GPIO  GPIO_PIN(GPIOB, 10) /* D1 */
#define VENTUNO_USART3_RX_GPIO  GPIO_PIN(GPIOB, 11) /* D0 */

#define VENTUNO_USART2_TX_GPIO  GPIO_PIN(GPIOE, 8)  /* JMISC */
#define VENTUNO_USART2_RX_GPIO  GPIO_PIN(GPIOE, 7)

#define VENTUNO_UART4_TX_GPIO   GPIO_PIN(GPIOA, 12) /* JMISC */
#define VENTUNO_UART4_RX_GPIO   GPIO_PIN(GPIOA, 11)

#define VENTUNO_IPC_USART       USART3
#define VENTUNO_IPC_TX_GPIO     VENTUNO_USART3_TX_GPIO
#define VENTUNO_IPC_RX_GPIO     VENTUNO_USART3_RX_GPIO

#define HAS_SPORT_UPDATE_CONNECTOR() (false)

#define INTERNAL_MODULE_ON()
#define INTERNAL_MODULE_OFF()
#define EXTERNAL_MODULE_ON()
#define EXTERNAL_MODULE_OFF()
#define IS_INTERNAL_MODULE_ON() (false)
#define IS_EXTERNAL_MODULE_ON() (false)
