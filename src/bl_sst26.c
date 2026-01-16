/*******************************************************************************
  MPLAB Harmony Application Source File

  Company:
    Microchip Technology Inc.

  File Name:
    bl_sst26.c

  Summary:
    SST26 Flash memory driver application.

  Description:
    Implements erase-write-read-verify cycle for SST26 flash memory.
 *******************************************************************************/

#include "bl_sst26.h"
#include "driver/sst26/drv_sst26.h"

#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

/* State name strings - must match BL_APP_STATES enum order */
static const char *const STATE_NAMES[] = {
    [BL_APP_STATE_INIT] = "INIT",
    [BL_APP_STATE_OPEN_DRIVER] = "OPEN_DRIVER",
    [BL_APP_STATE_GEOMETRY_GET] = "GEOMETRY_GET",
    [BL_APP_STATE_ERASE_FLASH] = "ERASE_FLASH",
    [BL_APP_STATE_ERASE_WAIT] = "ERASE_WAIT",
    [BL_APP_STATE_WRITE_MEMORY] = "WRITE_MEMORY",
    [BL_APP_STATE_WRITE_WAIT] = "WRITE_WAIT",
    [BL_APP_STATE_READ_MEMORY] = "READ_MEMORY",
    [BL_APP_STATE_READ_WAIT] = "READ_WAIT",
    [BL_APP_STATE_VERIFY_DATA] = "VERIFY_DATA",
    [BL_APP_STATE_SUCCESS] = "SUCCESS",
    [BL_APP_STATE_ERROR] = "ERROR",
    [BL_APP_STATE_IDLE] = "IDLE"};

#define STATE_COUNT (sizeof(STATE_NAMES) / sizeof(STATE_NAMES[0]))

/* Aligned buffers defined globally */
uint8_t CACHE_ALIGN writeBuffer[BUFFER_SIZE];
uint8_t CACHE_ALIGN readBuffer[BUFFER_SIZE];

/* Application data */
BL_SST26_DATA CACHE_ALIGN bl_appData;

static uint32_t erase_index = 0;
static uint32_t write_index = 0;
static uint32_t read_index = 0;

/* Helper to get state name safely */
static const char *get_state_name(BL_SST26_STATES state) {
  if (state < STATE_COUNT && STATE_NAMES[state] != NULL) {
    return STATE_NAMES[state];
  }
  return "UNKNOWN";
}

/* Logging macros */
#define LOG(fmt, ...)                                                          \
  do {                                                                         \
    printf("[%s]: " fmt "\n", __FUNCTION__, ##__VA_ARGS__);                    \
  } while (0)

#define LOG_STATE() LOG("state: %s", get_state_name(bl_appData.state))
#define LOG_STATE_EXT(fmt, ...)                                                \
  LOG("state: %s - " fmt, get_state_name(bl_appData.state), ##__VA_ARGS__)

/* Helper function for transfer status handling */
typedef enum {
  TRANSFER_RESULT_PENDING,
  TRANSFER_RESULT_COMPLETE,
  TRANSFER_RESULT_ERROR
} TransferResult;

static TransferResult check_transfer_status(DRV_HANDLE handle) {
  DRV_SST26_TRANSFER_STATUS status = DRV_SST26_TransferStatusGet(handle);

  switch (status) {
  case DRV_SST26_TRANSFER_COMPLETED:
    return TRANSFER_RESULT_COMPLETE;
  case DRV_SST26_TRANSFER_ERROR_UNKNOWN:
    return TRANSFER_RESULT_ERROR;
  default:
    return TRANSFER_RESULT_PENDING;
  }
}

/* State handlers */
static void handle_init(void) {
  LOG_STATE();
  if (DRV_SST26_Status(DRV_SST26_INDEX) == SYS_STATUS_READY) {
    bl_appData.state = BL_APP_STATE_OPEN_DRIVER;
  }
}

static void handle_open_driver(void) {
  LOG_STATE();
  bl_appData.handle = DRV_SST26_Open(DRV_SST26_INDEX, DRV_IO_INTENT_READWRITE);

  if (bl_appData.handle != DRV_HANDLE_INVALID) {
    bl_appData.state = BL_APP_STATE_GEOMETRY_GET;
  }
}

static void handle_geometry_get(void) {
  LOG_STATE();

  if (!DRV_SST26_GeometryGet(bl_appData.handle, &bl_appData.geometry)) {
    bl_appData.state = BL_APP_STATE_ERROR;
    return;
  }

  erase_index = 0;
  write_index = 0;
  bl_appData.state = BL_APP_STATE_ERASE_FLASH;
}

static void handle_erase_flash(void) {
  LOG("Erasing sector %lu ...",
      (unsigned long)(erase_index / bl_appData.geometry.erase_blockSize));

  if (!DRV_SST26_SectorErase(bl_appData.handle, MEM_START_ADDR + erase_index)) {
    bl_appData.state = BL_APP_STATE_ERROR;
    return;
  }
  bl_appData.state = BL_APP_STATE_ERASE_WAIT;
}

static void handle_erase_wait(void) {
  TransferResult result = check_transfer_status(bl_appData.handle);

  if (result == TRANSFER_RESULT_COMPLETE) {
    erase_index += bl_appData.geometry.erase_blockSize;
    bl_appData.state = (erase_index < BUFFER_SIZE) ? BL_APP_STATE_ERASE_FLASH
                                                   : BL_APP_STATE_WRITE_MEMORY;

    LOG("Erased sector starting from addr 0x%lx to 0x%lx",
        (MEM_START_ADDR + write_index), (MEM_START_ADDR + erase_index));

  } else if (result == TRANSFER_RESULT_ERROR) {
    bl_appData.state = BL_APP_STATE_ERROR;
    LOG("Erase error");
  }
}

static void handle_write_memory(void) {
  uint32_t write_address = MEM_START_ADDR + write_index;

  LOG("WRITE page %lu, at addr: 0x%lx",
      (unsigned long)(write_index / bl_appData.geometry.write_blockSize),
      write_address);

  if (!DRV_SST26_PageWrite(bl_appData.handle,
                           (uint32_t *)bl_appData.ptrWriteBuffer,
                           write_address)) {
    bl_appData.state = BL_APP_STATE_ERROR;
    return;
  }
  bl_appData.state = BL_APP_STATE_WRITE_WAIT;
}

static void handle_write_wait(void) {
  TransferResult result = check_transfer_status(bl_appData.handle);

  if (result == TRANSFER_RESULT_COMPLETE) {
    write_index += bl_appData.geometry.write_blockSize;

    if (write_index < BUFFER_SIZE) {
      bl_appData.state = BL_APP_STATE_WRITE_MEMORY;
    } else {
      // Writes done, prepare for Read, and
      // Reset Read index
      read_index = 0;
      bl_appData.state = BL_APP_STATE_READ_MEMORY;
    }
  } else if (result == TRANSFER_RESULT_ERROR) {
    bl_appData.state = BL_APP_STATE_ERROR;
  }
}

static void handle_read_memory(void) {
  // Calculate current addresses
  uint32_t read_address = MEM_START_ADDR + read_index;
  uint8_t *target_buffer = &bl_appData.ptrReadBuffer[read_index];

  // We use the same block size as write for symmetry (usually 256 bytes)
  // You can also use geometry.read_blockSize if available, but write_blockSize
  // is safe.
  uint32_t chunk_size = bl_appData.geometry.write_blockSize;

  LOG("READ chunk %lu, at addr: 0x%lx",
      (unsigned long)(read_index / chunk_size), read_address);

  // Casting target_buffer to (void*), because of the driver prototype
  if (!DRV_SST26_Read(bl_appData.handle, (void *)target_buffer, chunk_size,
                      read_address)) {
    bl_appData.state = BL_APP_STATE_ERROR;
    LOG("Read error at index %lu", read_index);
    return;
  }
  bl_appData.state = BL_APP_STATE_READ_WAIT;
}

static void handle_read_wait(void) {
  TransferResult result = check_transfer_status(bl_appData.handle);

  if (result == TRANSFER_RESULT_COMPLETE) {
    // Increment index by the chunk size used in Read
    read_index += bl_appData.geometry.write_blockSize;

    // Check if we are done
    if (read_index < BUFFER_SIZE) {
      bl_appData.state = BL_APP_STATE_READ_MEMORY; // Loop back
    } else {
      bl_appData.state = BL_APP_STATE_VERIFY_DATA; // Done
    }

  } else if (result == TRANSFER_RESULT_ERROR) {
    bl_appData.state = BL_APP_STATE_ERROR;
  }
}
static void handle_verify_data(void) {
  LOG_STATE();

  if (memcmp(bl_appData.ptrWriteBuffer, bl_appData.ptrReadBuffer,
             BUFFER_SIZE) == 0) {
    LOG("Verification OK");
    bl_appData.state = BL_APP_STATE_SUCCESS;
  } else {
    LOG("Verification FAILED");
    bl_appData.state = BL_APP_STATE_ERROR;
  }
}

static void handle_success(void) {
  LOG_STATE();
  DRV_SST26_Close(bl_appData.handle);
  bl_appData.state = BL_APP_STATE_IDLE;
}

static void handle_error(void) {
  LOG_STATE();
  DRV_SST26_Close(bl_appData.handle);
  bl_appData.state = BL_APP_STATE_IDLE;
}

/* Public functions */
void BL_SST26_Initialize(void) {
  LOG("Initializing SST26 flash");

  bl_appData.state = BL_APP_STATE_INIT;

  // --- LINK POINTERS TO ALIGNED MEMORY ---
  bl_appData.ptrWriteBuffer = writeBuffer; // Point to global write buffer
  bl_appData.ptrReadBuffer = readBuffer;   // Point to global read buffer

  // Initialize the write buffer content (using the pointer)
  for (uint32_t i = 0; i < BUFFER_SIZE; i++) {
    bl_appData.ptrWriteBuffer[i] = (uint8_t)i;
  }

  // Optional: Clear read buffer to be safe
  memset(bl_appData.ptrReadBuffer, 0, BUFFER_SIZE);
}

void BL_SST26_Tasks(void) {
  switch (bl_appData.state) {
  case BL_APP_STATE_INIT:
    handle_init();
    break;
  case BL_APP_STATE_OPEN_DRIVER:
    handle_open_driver();
    break;
  case BL_APP_STATE_GEOMETRY_GET:
    handle_geometry_get();
    break;
  case BL_APP_STATE_ERASE_FLASH:
    handle_erase_flash();
    break;
  case BL_APP_STATE_ERASE_WAIT:
    handle_erase_wait();
    break;
  case BL_APP_STATE_WRITE_MEMORY:
    handle_write_memory();
    break;
  case BL_APP_STATE_WRITE_WAIT:
    handle_write_wait();
    break;
  case BL_APP_STATE_READ_MEMORY:
    handle_read_memory();
    break;
  case BL_APP_STATE_READ_WAIT:
    handle_read_wait();
    break;
  case BL_APP_STATE_VERIFY_DATA:
    handle_verify_data();
    break;
  case BL_APP_STATE_SUCCESS:
    handle_success();
    break;
  case BL_APP_STATE_ERROR:
    handle_error();
    break;
  case BL_APP_STATE_IDLE: /* Do nothing */
    break;
  default:
    LOG("Unknown state: %d", bl_appData.state);
    bl_appData.state = BL_APP_STATE_ERROR;
    break;
  }
}

void BL_SST26_prepare_flash(void) {
  while (true) {
    switch (bl_appData.state) {
    case BL_APP_STATE_INIT:
      handle_init();
      break;
    case BL_APP_STATE_OPEN_DRIVER:
      handle_open_driver();
      break;
    case BL_APP_STATE_GEOMETRY_GET:
      handle_geometry_get();
      break;
    case BL_APP_STATE_ERASE_FLASH:
      return; // Exit without calling handle_erase_flash()
      // erasing is dynamically done during firmware upload
      break;
    case BL_APP_STATE_ERROR:
      handle_error();
      break;
    case BL_APP_STATE_IDLE: /* Do nothing */
      break;
    default:
      LOG("Unknown state: %d", bl_appData.state);
      bl_appData.state = BL_APP_STATE_ERROR;
      break;
    }
  }
}

BL_SST26_DATA *get_bl_appData(void) { return &bl_appData; }