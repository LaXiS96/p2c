#pragma once

#include <stdint.h>
#include <stddef.h>

void spiInit();
void spiWrite(const uint8_t *data, size_t len);
void spiRead(uint8_t *data, size_t len);
