#ifndef INC_APDS9960_H_
#define INC_APDS9960_H_

#include "stm32f4xx_hal.h"

/* I2C device address */
#define APDS9960_I2C_ADDR       (0x39 << 1)

/* Register map */
#define APDS9960_ENABLE         0x80
#define APDS9960_ATIME          0x81
#define APDS9960_WTIME          0x83
#define APDS9960_PPULSE         0x8E
#define APDS9960_CONTROL        0x8F
#define APDS9960_ID             0x92
#define APDS9960_STATUS         0x93
#define APDS9960_CDATAL         0x94
#define APDS9960_CDATAH         0x95
#define APDS9960_RDATAL         0x96
#define APDS9960_RDATAH         0x97
#define APDS9960_GDATAL         0x98
#define APDS9960_GDATAH         0x99
#define APDS9960_BDATAL         0x9A
#define APDS9960_BDATAH         0x9B
#define APDS9960_PDATA          0x9C
#define APDS9960_POFFSET_UR     0x9D
#define APDS9960_POFFSET_DL     0x9E
#define APDS9960_CONFIG2        0x90
#define APDS9960_GPENTH         0xA0
#define APDS9960_GEXTH          0xA1
#define APDS9960_GCONF1         0xA2
#define APDS9960_GCONF2         0xA3
#define APDS9960_GOFFSET_U      0xA4
#define APDS9960_GOFFSET_D      0xA5
#define APDS9960_GOFFSET_L      0xA7
#define APDS9960_GOFFSET_R      0xA9
#define APDS9960_GPULSE         0xA6
#define APDS9960_GCONF3         0xAA
#define APDS9960_GCONF4         0xAB
#define APDS9960_GFLVL          0xAE
#define APDS9960_GSTATUS        0xAF
#define APDS9960_GFIFO_U        0xFC
#define APDS9960_GFIFO_D        0xFD
#define APDS9960_GFIFO_L        0xFE
#define APDS9960_GFIFO_R        0xFF

/* ENABLE register bits */
#define APDS9960_PON            0x01
#define APDS9960_AEN            0x02
#define APDS9960_PEN            0x04
#define APDS9960_WEN            0x08
#define APDS9960_GEN            0x40

/* Gesture directions */
typedef enum {
    GESTURE_NONE  = 0,
    GESTURE_UP    = 1,
    GESTURE_DOWN  = 2,
    GESTURE_LEFT  = 3,
    GESTURE_RIGHT = 4
} APDS9960_Gesture_t;

/* RGB + Clear data struct */
typedef struct {
    uint16_t clear;
    uint16_t red;
    uint16_t green;
    uint16_t blue;
} APDS9960_Color_t;

/* Function prototypes */
HAL_StatusTypeDef    APDS9960_Init(I2C_HandleTypeDef *hi2c);
HAL_StatusTypeDef    APDS9960_ReadProximity(I2C_HandleTypeDef *hi2c, uint8_t *prox);
HAL_StatusTypeDef    APDS9960_ReadColor(I2C_HandleTypeDef *hi2c, APDS9960_Color_t *color);
APDS9960_Gesture_t   APDS9960_ReadGesture(I2C_HandleTypeDef *hi2c);
uint8_t              APDS9960_ProximityToCm(uint8_t prox);
const char*          APDS9960_GestureName(APDS9960_Gesture_t gesture);

#endif /* INC_APDS9960_H_ */
