/* PC gcc에는 newlib의 reent.h가 없어 FreeRTOS.h 컴파일용으로 최소 정의만 둔다. */
struct _reent { int _errno; };
#define _REENT_INIT_PTR(p) ((void)(p))
