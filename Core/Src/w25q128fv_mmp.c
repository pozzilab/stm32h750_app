#include "w25q128fv_mmp.h"

// Configura la MPU per la regione QSPI (0x90000000)
// Configurazione: Cacheable, Write-Through. Impedisce letture asincrone errate della CPU.
void W25Q_MPU_Config(void) {
    MPU_Region_InitTypeDef MPU_InitStruct = {0};

    // Disabilita la MPU prima della modifica
    HAL_MPU_Disable();

    MPU_InitStruct.Enable           = MPU_REGION_ENABLE;
    MPU_InitStruct.Number           = MPU_REGION_NUMBER0; // Scegli un indice di regione libero
    MPU_InitStruct.BaseAddress      = QSPI_BASE_ADDRESS;
    MPU_InitStruct.Size             = MPU_REGION_SIZE_16MB; // Dimensione esatta del chip
    MPU_InitStruct.SubRegionDisable = 0x00;
    
    // Attributi di memoria per esecuzione codice e stabilità dati
    MPU_InitStruct.AccessPermission = MPU_REGION_FULL_ACCESS;
    MPU_InitStruct.DisableExec      = MPU_INSTRUCTION_ACCESS_ENABLE; // Permette XIP (Esecuzione Codice)
    MPU_InitStruct.TypeExtField     = MPU_TEX_LEVEL0;
    MPU_InitStruct.IsCacheable      = MPU_ACCESS_CACHEABLE;
    MPU_InitStruct.IsBufferable     = MPU_ACCESS_NOT_BUFFERABLE;
    MPU_InitStruct.IsShareable      = MPU_ACCESS_NOT_SHAREABLE;

    HAL_MPU_ConfigRegion(&MPU_InitStruct);

    // Riabilita la MPU
    HAL_MPU_Enable(MPU_PRIVILEGED_DEFAULT);
}

// Invia il comando Write Enable alla Flash
static uint8_t W25Q_WriteEnable(QSPI_HandleTypeDef *hqspi) {
    QSPI_CommandTypeDef s_command = {0};
    s_command.InstructionMode = QSPI_INSTRUCTION_1_LINE;
    s_command.Instruction     = W25Q_CMD_WRITE_ENABLE;
    s_command.DataMode        = QSPI_DATA_NONE;
    
    return HAL_QSPI_Command(hqspi, &s_command, HAL_QPSI_TIMEOUT_DEFAULT_VALUE);
}

// Attende il completamento dei cicli di scrittura/cancellazione interni della Flash
static uint8_t W25Q_WaitForBusy(QSPI_HandleTypeDef *hqspi, uint32_t Timeout) {
    QSPI_CommandTypeDef s_command = {0};
    uint8_t status = 0;
    uint32_t tickstart = HAL_GetTick();

    s_command.InstructionMode = QSPI_INSTRUCTION_1_LINE;
    s_command.Instruction     = W25Q_CMD_READ_STATUS_REG1;
    s_command.DataMode        = QSPI_DATA_1_LINE;
    s_command.NbData          = 1;

    do {
        if (HAL_QSPI_Command(hqspi, &s_command, HAL_QPSI_TIMEOUT_DEFAULT_VALUE) != HAL_OK) return HAL_ERROR;
        if (HAL_QSPI_Receive(hqspi, &status, HAL_QPSI_TIMEOUT_DEFAULT_VALUE) != HAL_OK) return HAL_ERROR;
        if ((HAL_GetTick() - tickstart) > Timeout) return HAL_TIMEOUT;
    } while ((status & W25Q_STATUS_REG1_BUSY) != 0);

    return HAL_OK;
}

// Inizializza la Flash e forza il bit Quad Enable (QE)
uint8_t W25Q_Init(QSPI_HandleTypeDef *hqspi) {
    QSPI_CommandTypeDef s_command = {0};
    uint8_t reg2 = 0;

    // Leggi Status Register 2
    s_command.InstructionMode = QSPI_INSTRUCTION_1_LINE;
    s_command.Instruction     = W25Q_CMD_READ_STATUS_REG2;
    s_command.DataMode        = QSPI_DATA_1_LINE;
    s_command.NbData          = 1;

    if (HAL_QSPI_Command(hqspi, &s_command, HAL_QPSI_TIMEOUT_DEFAULT_VALUE) != HAL_OK) return HAL_ERROR;
    if (HAL_QSPI_Receive(hqspi, &reg2, HAL_QPSI_TIMEOUT_DEFAULT_VALUE) != HAL_OK) return HAL_ERROR;

    // Se QE è 0, abilita la modalità Quad permanently
    if ((reg2 & W25Q_STATUS_REG2_QE) == 0) {
        if (W25Q_WriteEnable(hqspi) != HAL_OK) return HAL_ERROR;
        reg2 |= W25Q_STATUS_REG2_QE;

        s_command.Instruction = W25Q_CMD_WRITE_STATUS_REG2;
        if (HAL_QSPI_Command(hqspi, &s_command, HAL_QPSI_TIMEOUT_DEFAULT_VALUE) != HAL_OK) return HAL_ERROR;
        if (HAL_QSPI_Transmit(hqspi, &reg2, HAL_QPSI_TIMEOUT_DEFAULT_VALUE) != HAL_OK) return HAL_ERROR;
        if (W25Q_WaitForBusy(hqspi, 1000) != HAL_OK) return HAL_ERROR;
    }
    return HAL_OK;
}

// ABILITA LA MODALITÀ MEMORY-MAPPED (La memoria diventa leggibile all'indirizzo 0x90000000)
uint8_t W25Q_EnableMemoryMappedMode(QSPI_HandleTypeDef *hqspi) {
    QSPI_CommandTypeDef s_command = {0};
    QSPI_MemoryMappedTypeDef s_mem_mapped_cfg = {0};

    // Configurazione del comando Fast Read Quad I/O (0xEB)
    s_command.InstructionMode    = QSPI_INSTRUCTION_1_LINE;
    s_command.Instruction        = W25Q_CMD_FAST_READ_QUAD_IO; 
    s_command.AddressMode        = QSPI_ADDRESS_4_LINES;
    s_command.AddressSize        = QSPI_ADDRESS_24_BITS;
    s_command.AlternateByteMode  = QSPI_ALTERNATE_BYTES_4_LINES;
    s_command.AlternateBytesSize = QSPI_ALTERNATE_BYTES_8_BITS;
    s_command.AlternateBytes     = 0x00; // Mantiene attiva la comunicazione continua
    s_command.DummyCycles        = 4;    // dummy fissi da datasheet Winbond per comando 0xEB
    s_command.DataMode           = QSPI_DATA_4_LINES;

    s_mem_mapped_cfg.TimeOutActivation = QSPI_TIMEOUT_COUNTER_DISABLE;

    // Svuota la cache D-Cache prima di mappare la periferica per evitare disallineamenti stantii
    SCB_CleanInvalidateDCache();

    if (HAL_QSPI_MemoryMapped(hqspi, &s_command, &s_mem_mapped_cfg) != HAL_OK) {
        return HAL_ERROR;
    }
    return HAL_OK;
}

// DISABILITA LA MODALITÀ MEMORY-MAPPED (Necessario per poter scrivere o cancellare)
uint8_t W25Q_DisableMemoryMappedMode(QSPI_HandleTypeDef *hqspi) {
    // Invia un comando di Abort per disconnettere la periferica QSPI dal bus di memoria interno della CPU
    if (HAL_QSPI_Abort(hqspi) != HAL_OK) {
        return HAL_ERROR;
    }
    
    // Riavvia l'hardware QSPI per rimetterlo nello stato di ricezione/trasmissione standard
    HAL_QSPI_DeInit(hqspi);
    return HAL_QSPI_Init(hqspi);
}

// Cancella un settore (Eseguibile solo se NON in Memory-Mapped Mode)
uint8_t W25Q_EraseSector(QSPI_HandleTypeDef *hqspi, uint32_t SectorAddress) {
    QSPI_CommandTypeDef s_command = {0};
    if (W25Q_WriteEnable(hqspi) != HAL_OK) return HAL_ERROR;

    s_command.InstructionMode = QSPI_INSTRUCTION_1_LINE;
    s_command.Instruction     = W25Q_CMD_SECTOR_ERASE_4KB;
    s_command.AddressMode     = QSPI_ADDRESS_1_LINE;
    s_command.AddressSize     = QSPI_ADDRESS_24_BITS;
    s_command.Address         = SectorAddress;
    s_command.DataMode        = QSPI_DATA_NONE;

    if (HAL_QSPI_Command(hqspi, &s_command, HAL_QPSI_TIMEOUT_DEFAULT_VALUE) != HAL_OK) return HAL_ERROR;
    return W25Q_WaitForBusy(hqspi, 1000);
}

// Scrive una pagina (Eseguibile solo se NON in Memory-Mapped Mode)
uint8_t W25Q_WritePage(QSPI_HandleTypeDef *hqspi, uint32_t PageAddress, uint8_t *pData, uint32_t Size) {
    QSPI_CommandTypeDef s_command = {0};
    if (Size > W25Q_PAGE_SIZE || Size == 0) return HAL_ERROR;
    if (W25Q_WriteEnable(hqspi) != HAL_OK) return HAL_ERROR;

    s_command.InstructionMode = QSPI_INSTRUCTION_1_LINE;
    s_command.Instruction     = W25Q_CMD_QUAD_PAGE_PROGRAM;
    s_command.AddressMode     = QSPI_ADDRESS_1_LINE;
    s_command.AddressSize     = QSPI_ADDRESS_24_BITS;
    s_command.Address         = PageAddress;
    s_command.DataMode        = QSPI_DATA_4_LINES;
    s_command.NbData          = Size;

    if (HAL_QSPI_Command(hqspi, &s_command, HAL_QPSI_TIMEOUT_DEFAULT_VALUE) != HAL_OK) return HAL_ERROR;
    if (HAL_QSPI_Transmit(hqspi, pData, HAL_QPSI_TIMEOUT_DEFAULT_VALUE) != HAL_OK) return HAL_ERROR;
    return W25Q_WaitForBusy(hqspi, 100);
}
