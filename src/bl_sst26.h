/*******************************************************************************
  MPLAB Harmony Application Header File

  Company:
    Microchip Technology Inc.

  File Name:
    bl_sst26.h

  Summary:
    This header file provides prototypes and definitions for the application.

  Description:
    This header file provides function prototypes and data type definitions for
    the application.  Some of these are required by the system (such as the
    "BL_SST26_Initialize" and "BL_SST26_Tasks" prototypes) and some of them are
only used internally by the application (such as the "BL_SST26_STATES"
definition).  Both are defined here for convenience.
*******************************************************************************/

#ifndef _BL_SST26_H
#define _BL_SST26_H

// *****************************************************************************
// *****************************************************************************
// Section: Included Files
// *****************************************************************************
// *****************************************************************************

#include "configuration.h"
#include "driver/driver_common.h"
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>

#include "driver/sst26/drv_sst26.h"

// DOM-IGNORE-BEGIN
#ifdef __cplusplus // Provide C++ Compatibility

extern "C" {

#endif
// DOM-IGNORE-END

// *****************************************************************************
// *****************************************************************************
// Section: Type Definitions
// *****************************************************************************
// *****************************************************************************

// *****************************************************************************
/* Application states

  Summary:
    Application states enumeration

  Description:
    This enumeration defines the valid application states.  These states
    determine the behavior of the application at various times.
*/

/* Configuration */
#define MEM_START_ADDR 0x00000000
#define PAGE_QTY 80 // increase value to hit address 0x4000
#define BUFFER_SIZE (256 * PAGE_QTY) // 256 page write and how many of them

typedef enum {
  /* Application's state machine's initial state. */
  BL_SST26_STATE_INIT = 0,
  BL_SST26_STATE_SERVICE_TASKS,
  /* TODO: Define states used by the application state machine. */

  BL_APP_STATE_INIT,
  BL_APP_STATE_OPEN_DRIVER,
  BL_APP_STATE_GEOMETRY_GET,
  BL_APP_STATE_ERASE_FLASH,
  BL_APP_STATE_ERASE_WAIT,
  BL_APP_STATE_WRITE_MEMORY,
  BL_APP_STATE_WRITE_WAIT,
  BL_APP_STATE_READ_MEMORY,
  BL_APP_STATE_READ_WAIT,
  BL_APP_STATE_VERIFY_DATA,
  BL_APP_STATE_SUCCESS,
  BL_APP_STATE_ERROR,
  BL_APP_STATE_IDLE,

} BL_SST26_STATES;

// *****************************************************************************
/* Application Data

  Summary:
    Holds application data

  Description:
    This structure holds the application's data.

  Remarks:
    Application strings and buffers are be defined outside this structure.
 */

typedef struct {
  BL_SST26_STATES state;
  DRV_HANDLE handle;
  DRV_SST26_GEOMETRY geometry;
  // Use pointers instead of arrays inside the struct
  uint8_t *ptrWriteBuffer; 
  uint8_t *ptrReadBuffer;
} BL_SST26_DATA;

// *****************************************************************************
// *****************************************************************************
// Section: Application Callback Routines
// *****************************************************************************
// *****************************************************************************
/* These routines are called by drivers when certain events occur.
 */

// *****************************************************************************
// *****************************************************************************
// Section: Application Initialization and State Machine Functions
// *****************************************************************************
// *****************************************************************************

/*******************************************************************************
  Function:
    void BL_SST26_Initialize ( void )

  Summary:
     MPLAB Harmony application initialization routine.

  Description:
    This function initializes the Harmony application.  It places the
    application in its initial state and prepares it to run so that its
    BL_SST26_Tasks function can be called.

  Precondition:
    All other system initialization routines should be called before calling
    this routine (in "SYS_Initialize").

  Parameters:
    None.

  Returns:
    None.

  Example:
    <code>
    BL_SST26_Initialize();
    </code>

  Remarks:
    This routine must be called from the SYS_Initialize function.
*/

void BL_SST26_Initialize(void);

/*******************************************************************************
  Function:
    void BL_SST26_Tasks ( void )

  Summary:
    MPLAB Harmony Demo application tasks function

  Description:
    This routine is the Harmony Demo application's tasks function.  It
    defines the application's state machine and core logic.

  Precondition:
    The system and application initialization ("SYS_Initialize") should be
    called before calling this.

  Parameters:
    None.

  Returns:
    None.

  Example:
    <code>
    BL_SST26_Tasks();
    </code>

  Remarks:
    This routine must be called from SYS_Tasks() routine.
 */

void BL_SST26_Tasks(void);

void BL_SST26_prepare_flash(void);

BL_SST26_DATA *get_bl_appData(void);

// DOM-IGNORE-BEGIN
#ifdef __cplusplus
}
#endif
// DOM-IGNORE-END

#endif /* _BL_SST26_H */

/*******************************************************************************
 End of File
 */
