/* Core/common/i2c_bus.h — shared blocking I2C1 access for the RTC and OLED */
#ifndef I2C_BUS_H
#define I2C_BUS_H

#include <stdbool.h>
#include <stdint.h>

bool i2c_bus_init(void);
bool i2c_bus_recover(void);
bool i2c_bus_probe(uint8_t address_7bit);
bool i2c_bus_write(uint8_t address_7bit, const uint8_t *data, uint16_t size);
bool i2c_bus_write_register(uint8_t address_7bit, uint8_t reg,
                            const uint8_t *data, uint16_t size);
bool i2c_bus_read_register(uint8_t address_7bit, uint8_t reg,
                           uint8_t *data, uint16_t size);

#endif
