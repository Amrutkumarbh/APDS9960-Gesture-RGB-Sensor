#include "apds9960.h"
#include <stdlib.h>
#include <stdio.h>

/* ── internal helpers ── */

static HAL_StatusTypeDef apds_write(I2C_HandleTypeDef *hi2c, uint8_t reg, uint8_t val)
{
    return HAL_I2C_Mem_Write(hi2c, APDS9960_I2C_ADDR,
                             reg, I2C_MEMADD_SIZE_8BIT,
                             &val, 1, 100);
}

static HAL_StatusTypeDef apds_read(I2C_HandleTypeDef *hi2c, uint8_t reg,
                                    uint8_t *buf, uint16_t len)
{
    return HAL_I2C_Mem_Read(hi2c, APDS9960_I2C_ADDR,
                            reg, I2C_MEMADD_SIZE_8BIT,
                            buf, len, 100);
}

/* ── init ── */

HAL_StatusTypeDef APDS9960_Init(I2C_HandleTypeDef *hi2c)
{
    uint8_t id = 0;

    /* Verify chip ID - accept all known revisions */
    if (apds_read(hi2c, APDS9960_ID, &id, 1) != HAL_OK) return HAL_ERROR;
    printf("Chip ID: 0x%02X\r\n", id);
    if (id != 0xAB && id != 0xA8) return HAL_ERROR;

    /* Power on */
    if (apds_write(hi2c, APDS9960_ENABLE, APDS9960_PON) != HAL_OK) return HAL_ERROR;
    HAL_Delay(10);

    /* ALS integration time ~50ms */
    if (apds_write(hi2c, APDS9960_ATIME,   0xB6) != HAL_OK) return HAL_ERROR;

    /* Proximity: 4 pulses, 8us pulse length */
    if (apds_write(hi2c, APDS9960_PPULSE,  0x89) != HAL_OK) return HAL_ERROR;

    /* LED drive 100mA, 4x ALS gain, 4x prox gain */
    if (apds_write(hi2c, APDS9960_CONTROL, 0x01) != HAL_OK) return HAL_ERROR;

    /* Gesture engine config */
    if (apds_write(hi2c, APDS9960_GPENTH,  0x28) != HAL_OK) return HAL_ERROR;
    if (apds_write(hi2c, APDS9960_GEXTH,   0x1E) != HAL_OK) return HAL_ERROR;
    if (apds_write(hi2c, APDS9960_GCONF1,  0x40) != HAL_OK) return HAL_ERROR;
    if (apds_write(hi2c, APDS9960_GCONF2,  0x40) != HAL_OK) return HAL_ERROR;
    if (apds_write(hi2c, APDS9960_GPULSE,  0xC9) != HAL_OK) return HAL_ERROR;
    if (apds_write(hi2c, APDS9960_GCONF3,  0x00) != HAL_OK) return HAL_ERROR;
    if (apds_write(hi2c, APDS9960_GCONF4,  0x02) != HAL_OK) return HAL_ERROR;

    /* Enable PON + AEN + PEN + GEN */
    uint8_t en = APDS9960_PON | APDS9960_AEN | APDS9960_PEN | APDS9960_GEN;
    if (apds_write(hi2c, APDS9960_ENABLE, en) != HAL_OK) return HAL_ERROR;

    HAL_Delay(50);
    return HAL_OK;
}

/* ── proximity ── */

HAL_StatusTypeDef APDS9960_ReadProximity(I2C_HandleTypeDef *hi2c, uint8_t *prox)
{
    return apds_read(hi2c, APDS9960_PDATA, prox, 1);
}

/* ── distance estimation ──
 * The APDS-9960 proximity value (0-255) is NOT linear to distance.
 * It follows an inverse-square relationship with the reflected IR.
 * This LUT gives approximate distance in cm for a white diffuse surface.
 * Accuracy: +/- 1-2 cm in the 2-15cm range.
 * Beyond 15cm the proximity value is too noisy to be reliable.
 */
uint8_t APDS9960_ProximityToCm(uint8_t prox)
{
    if (prox >= 200) return 2;
    if (prox >= 150) return 3;
    if (prox >= 100) return 4;
    if (prox >= 70)  return 5;
    if (prox >= 50)  return 6;
    if (prox >= 35)  return 7;
    if (prox >= 25)  return 8;
    if (prox >= 18)  return 9;
    if (prox >= 13)  return 10;
    if (prox >= 9)   return 12;
    if (prox >= 6)   return 14;
    if (prox >= 4)   return 16;
    if (prox >= 2)   return 20;
    return 255; /* out of range */
}

/* ── color / ALS ── */

HAL_StatusTypeDef APDS9960_ReadColor(I2C_HandleTypeDef *hi2c, APDS9960_Color_t *color)
{
    uint8_t status = 0;
    uint8_t buf[8];

    /* Wait for ALS valid bit (AVALID) in STATUS register */
    uint8_t timeout = 10;
    do {
        HAL_Delay(6);
        if (apds_read(hi2c, APDS9960_STATUS, &status, 1) != HAL_OK) return HAL_ERROR;
        timeout--;
    } while (!(status & 0x01) && timeout > 0);

    if (!(status & 0x01)) return HAL_TIMEOUT;

    if (apds_read(hi2c, APDS9960_CDATAL, buf, 8) != HAL_OK) return HAL_ERROR;

    color->clear = (uint16_t)(buf[1] << 8 | buf[0]);
    color->red   = (uint16_t)(buf[3] << 8 | buf[2]);
    color->green = (uint16_t)(buf[5] << 8 | buf[4]);
    color->blue  = (uint16_t)(buf[7] << 8 | buf[6]);
    return HAL_OK;
}

/* ── gesture name helper ── */

const char* APDS9960_GestureName(APDS9960_Gesture_t gesture)
{
    switch (gesture)
    {
        case GESTURE_UP:    return "UP";
        case GESTURE_DOWN:  return "DOWN";
        case GESTURE_LEFT:  return "LEFT";
        case GESTURE_RIGHT: return "RIGHT";
        default:            return "NONE";
    }
}

/* ── gesture ── */

APDS9960_Gesture_t APDS9960_ReadGesture(I2C_HandleTypeDef *hi2c)
{
    uint8_t gstatus = 0;
    uint8_t gflvl   = 0;
    uint8_t fifo_data[128];
    uint8_t fifo_packets;

    /* Check GVALID bit in GSTATUS */
    if (apds_read(hi2c, APDS9960_GSTATUS, &gstatus, 1) != HAL_OK) return GESTURE_NONE;
    if (!(gstatus & 0x01)) return GESTURE_NONE;

    /* How many 4-byte packets are in the FIFO? */
    if (apds_read(hi2c, APDS9960_GFLVL, &gflvl, 1) != HAL_OK) return GESTURE_NONE;
    if (gflvl == 0) return GESTURE_NONE;

    /* Cap at 32 packets (128 bytes) to stay within buffer */
    fifo_packets = (gflvl > 32) ? 32 : gflvl;
    uint16_t bytes_to_read = fifo_packets * 4;

    if (apds_read(hi2c, APDS9960_GFIFO_U, fifo_data, bytes_to_read) != HAL_OK)
        return GESTURE_NONE;

    /* Accumulate UP-DOWN and LEFT-RIGHT deltas across all packets */
    int16_t ud_delta = 0;
    int16_t lr_delta = 0;

    for (uint8_t i = 0; i < bytes_to_read; i += 4)
    {
        uint8_t u = fifo_data[i];
        uint8_t d = fifo_data[i + 1];
        uint8_t l = fifo_data[i + 2];
        uint8_t r = fifo_data[i + 3];

        /* Only process packet if all photodiodes are above noise floor */
        if (u > 10 && d > 10 && l > 10 && r > 10)
        {
            ud_delta += (int16_t)u - (int16_t)d;
            lr_delta += (int16_t)l - (int16_t)r;
        }
    }

    /* Clear gesture FIFO */
    apds_write(hi2c, APDS9960_GCONF4, 0x02);

    /* Need minimum delta to avoid false triggers */
    if (abs(ud_delta) < 15 && abs(lr_delta) < 15) return GESTURE_NONE;

    /* Decode direction from the dominant axis */
    if (abs(ud_delta) > abs(lr_delta))
    {
        return (ud_delta > 0) ? GESTURE_UP : GESTURE_DOWN;
    }
    else
    {
        return (lr_delta > 0) ? GESTURE_LEFT : GESTURE_RIGHT;
    }
}
