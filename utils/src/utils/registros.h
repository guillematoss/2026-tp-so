#ifndef UTILS_REGISTROS_H_
#define UTILS_REGISTROS_H_

#include <utils/base.h>
#include <utils/serializacion.h>

/*============================================
lucas(1/9): MENSAJE PARA EL CORE:  (cuando lo tengas, elimina este bloque de comentario xd)
header dedicada para todo lo que tiene que ver con registros, lo pongo en compartidos porque basicamente en el planificador
lo necesito para hacer la somulacion del cambio de contexto que forma parte la estructura del job, igual no quiero tocar mucho
para no complicarte, por mi parte solo pondre lo que necesito ahor
==========================================================*/

typedef struct {
    uint32_t pc;
    uint32_t p0, p1, p2, p3, p4, p5;
    uint32_t ax, bx, cx, dx;
    uint32_t e1, e2, e3;
} t_registros;

#endif