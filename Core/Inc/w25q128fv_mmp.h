#ifndef __W25Q128FV_MMP_H
#define __W25Q128FV_MMP_H

#include "stm32h7xx_hal.h"

// Configurazione Geometrica Flash
#define W25Q_FLASH_SIZE             0x1000000 // 16 MegaByte
#define W25Q_PAGE_SIZE              0x100     // 256 Byte
#define W25Q_SECTOR_SIZE            0x1000    // 4 KByte

// Registro dei comandi Winbond
#define W25Q_CMD_WRITE_ENABLE       0x06
#define W25Q_CMD_READ_STATUS_REG1   0x05
#define W25Q_CMD_READ_STATUS_REG2   0x35
#define W25Q_CMD_WRITE_STATUS_REG2  0x31
#define W25Q_CMD_QUAD_PAGE_PROGRAM  0x32
#define W25Q_CMD_SECTOR_ERASE_4KB   0x20
#define W25Q_CMD_FAST_READ_QUAD_IO  0xEB

// Bit di Stato
#define W25Q_STATUS_REG1_BUSY       0x01
#define W25Q_STATUS_REG2_QE         0x02

// Indirizzo Base Memory-Mapped per QSPI (Bank 1)
#define QSPI_BASE_ADDRESS           0x90000000

// Prototipi delle Funzioni
void    W25Q_MPU_Config(void);
uint8_t W25Q_Init(QSPI_HandleTypeDef *hqspi);
uint8_t W25Q_EnableMemoryMappedMode(QSPI_HandleTypeDef *hqspi);
uint8_t W25Q_DisableMemoryMappedMode(QSPI_HandleTypeDef *hqspi);

// Funzioni di scrittura utilizzabili solo fuori dalla modalità mmp
uint8_t W25Q_EraseSector(QSPI_HandleTypeDef *hqspi, uint32_t SectorAddress);
uint8_t W25Q_WritePage(QSPI_HandleTypeDef *hqspi, uint32_t PageAddress, uint8_t *pData, uint32_t Size);

#endif /* __W25Q128FV_MMP_H */
