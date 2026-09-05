#ifndef CORE_REGISTROS_H_
#define CORE_REGISTROS_H_

#include <utils/base.h>
#include <utils/conexion.h>

typedef struct {
    uint32_t pc;
    uint32_t p0;
    uint32_t p1;
    uint32_t p2;
    uint32_t p3;
    uint32_t p4;
    uint32_t p5;
    uint32_t ax;
    uint32_t bx;
    uint32_t cx;
    uint32_t dx;
    uint32_t e1;
    uint32_t e2;
    uint32_t e3;
} t_reg;

#endif