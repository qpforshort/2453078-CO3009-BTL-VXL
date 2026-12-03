#include "main.h"
#include "module_io.h"
#include "module_config.h"

/* Reference-kit transport: foreground HAL polling, not register-level I2C.
 * start() queues one transfer; poll() executes it once. The dispatcher keeps
 * LCD and DHT20 ownership separate. Never call this adapter from an ISR.
 * The 2 ms argument matches the supplied reference driver; HAL may spend
 * additional time in internal BUSY waits. It is not a hard WCET guarantee. */
extern I2C_HandleTypeDef hi2c1;
static uint8_t active, address7, count;
static uint8_t *buffer;
static BusOperation operation;

void module_bus_cancel(void)
{
    /* HAL transfers finish synchronously in poll(); no transfer is in flight
     * between calls. Do not reset peripheral registers behind the HAL handle. */
    active = 0U;
}

uint8_t module_bus_start(BusOperation op, uint8_t address,
                         uint8_t *data, uint8_t length)
{
    if (active || address < 8U || address > 0x77U ||
        (unsigned)op > BUS_RX ||
        (op != BUS_PROBE && !data) ||
        (op == BUS_TX && (length == 0U || length > 8U)) ||
        (op == BUS_RX && length != 1U && length != 3U && length != 7U))
        return 0U;
    operation = op;
    address7 = address;
    buffer = data;
    count = length;
    active = 1U;
    return 1U;
}

BusResult module_bus_poll(void)
{
    HAL_StatusTypeDef status;
    uint16_t address;
    uint32_t error;
    if (!active) return BUS_ERROR;
    address = (uint16_t)((uint16_t)address7 << 1U);
    if (operation == BUS_PROBE) {
        status = HAL_I2C_IsDeviceReady(&hi2c1, address, 1U,
                                       I2C_TRANSFER_TIMEOUT_MS);
    } else if (operation == BUS_TX) {
        status = HAL_I2C_Master_Transmit(&hi2c1, address, buffer, count,
                                         I2C_TRANSFER_TIMEOUT_MS);
    } else {
        status = HAL_I2C_Master_Receive(&hi2c1, address, buffer, count,
                                        I2C_TRANSFER_TIMEOUT_MS);
    }
    error = HAL_I2C_GetError(&hi2c1);
    active = 0U;
    if (status == HAL_OK) return BUS_OK;
    if (status == HAL_TIMEOUT || (error & HAL_I2C_ERROR_TIMEOUT))
        return BUS_TIMEOUT;
    if (status == HAL_ERROR && error == HAL_I2C_ERROR_AF)
        return BUS_NACK;
    /* IsDeviceReady in the bundled HAL can exhaust its single attempt
     * after an address NACK without setting ErrorCode. */
    if (operation == BUS_PROBE && status == HAL_ERROR &&
        error == HAL_I2C_ERROR_NONE) return BUS_NACK;
    return BUS_ERROR;
}
