#include <errno.h>
#include <stdint.h>

void *_sbrk(ptrdiff_t incr)
{
    extern uint8_t _end;
    static uint8_t *heap_end = NULL;
    uint8_t *prev_heap_end;

    if (heap_end == NULL)
    {
        heap_end = &_end;
    }

    prev_heap_end = heap_end;
    heap_end += incr;

    return (void *)prev_heap_end;
}
