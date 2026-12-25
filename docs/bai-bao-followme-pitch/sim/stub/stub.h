#pragma once
#include <stdint.h>
#include <stdbool.h>
#include <string.h>
#include <math.h>
typedef void *UAVObjHandle; typedef struct {int x;} UAVObjMetadata; typedef struct {int x;} UAVObjEvent;
typedef void (*UAVObjEventCallback)(UAVObjEvent *); typedef void *xQueueHandle;
#define UAVObjectFieldToArray( type, var ) (( type##Array *)&(var))->array
extern int32_t UAVObjGetData(UAVObjHandle, void *); extern int32_t UAVObjSetData(UAVObjHandle, const void *);
#define G(n) static inline __attribute__((unused)) int32_t n
extern int32_t UAVObjGetInstanceData(UAVObjHandle, uint16_t, void *); extern int32_t UAVObjSetInstanceData(UAVObjHandle, uint16_t, const void *);
extern int32_t UAVObjConnectQueue(UAVObjHandle, xQueueHandle, uint8_t); extern int32_t UAVObjConnectCallback(UAVObjHandle, UAVObjEventCallback, uint8_t, bool);
extern int32_t UAVObjConnectFastCallback(UAVObjHandle, UAVObjEventCallback, uint8_t);
extern uint16_t UAVObjCreateInstance(UAVObjHandle); extern void UAVObjRequestUpdate(UAVObjHandle); extern void UAVObjRequestInstanceUpdate(UAVObjHandle, uint16_t);
extern void UAVObjUpdated(UAVObjHandle); extern void UAVObjInstanceUpdated(UAVObjHandle, uint16_t); extern void UAVObjLogging(UAVObjHandle); extern void UAVObjInstanceLogging(UAVObjHandle, uint16_t);
extern int32_t UAVObjGetMetadata(UAVObjHandle, UAVObjMetadata *); extern int32_t UAVObjSetMetadata(UAVObjHandle, const UAVObjMetadata *); extern int8_t UAVObjReadOnly(UAVObjHandle);
#define EV_MASK_ALL_UPDATES 0
typedef uint32_t portTickType; 
#define portTICK_RATE_MS 1
extern portTickType xTaskGetTickCount(void);
#define RAD2DEG(rad) ((rad) * (180.0f / 3.14159265358979323846f))
#define DEG2RAD(deg) ((deg) * (3.14159265358979323846f / 180.0f))
#define IS_REAL(f) (isfinite(f))
