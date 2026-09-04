#include <utils/registros.h>

void buffer_agregar_registros(Buffer *buffer, const t_registros *registros) {
    buffer_agregar_uint32(buffer, registros->pc);
    buffer_agregar_uint32(buffer, registros->p0);
    buffer_agregar_uint32(buffer, registros->p1);
    buffer_agregar_uint32(buffer, registros->p2);
    buffer_agregar_uint32(buffer, registros->p3);
    buffer_agregar_uint32(buffer, registros->p4);
    buffer_agregar_uint32(buffer, registros->p5);
    buffer_agregar_uint32(buffer, registros->ax);
    buffer_agregar_uint32(buffer, registros->bx);
    buffer_agregar_uint32(buffer, registros->cx);
    buffer_agregar_uint32(buffer, registros->dx);
    buffer_agregar_uint32(buffer, registros->e1);
    buffer_agregar_uint32(buffer, registros->e2);
    buffer_agregar_uint32(buffer, registros->e3);
}

void buffer_leer_registros(Buffer *buffer, t_registros *registros) {
    registros->pc = buffer_leer_uint32(buffer);
    registros->p0 = buffer_leer_uint32(buffer);
    registros->p1 = buffer_leer_uint32(buffer);
    registros->p2 = buffer_leer_uint32(buffer);
    registros->p3 = buffer_leer_uint32(buffer);
    registros->p4 = buffer_leer_uint32(buffer);
    registros->p5 = buffer_leer_uint32(buffer);
    registros->ax = buffer_leer_uint32(buffer);
    registros->bx = buffer_leer_uint32(buffer);
    registros->cx = buffer_leer_uint32(buffer);
    registros->dx = buffer_leer_uint32(buffer);
    registros->e1 = buffer_leer_uint32(buffer);
    registros->e2 = buffer_leer_uint32(buffer);
    registros->e3 = buffer_leer_uint32(buffer);
}