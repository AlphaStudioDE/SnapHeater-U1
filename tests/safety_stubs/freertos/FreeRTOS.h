#pragma once
#include <assert.h>
#ifdef _WIN32
#include <windows.h>
#else
#include <pthread.h>
typedef pthread_mutex_t SRWLOCK;
#define SRWLOCK_INIT PTHREAD_MUTEX_INITIALIZER
#define InitializeSRWLock(h) assert(pthread_mutex_init(h,NULL)==0)
#define AcquireSRWLockExclusive(h) assert(pthread_mutex_lock(h)==0)
#define TryAcquireSRWLockExclusive(h) (pthread_mutex_trylock(h)==0)
#define ReleaseSRWLockExclusive(h) assert(pthread_mutex_unlock(h)==0)
#endif
#define configASSERT(x) assert(x)
#define portMAX_DELAY 0xffffffffU
#define pdTRUE 1
typedef SRWLOCK portMUX_TYPE;
#define portMUX_INITIALIZER_UNLOCKED SRWLOCK_INIT
#define portENTER_CRITICAL(p) AcquireSRWLockExclusive(p)
#define portEXIT_CRITICAL(p) ReleaseSRWLockExclusive(p)
