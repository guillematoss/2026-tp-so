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

uint32_t *obtener_puntero_registro(t_registros *registros, char *nombre_registro) {
    if (strcmp(nombre_registro, "PC") == 0) return &registros->pc;
    if (strcmp(nombre_registro, "P0") == 0) return &registros->p0;
    if (strcmp(nombre_registro, "P1") == 0) return &registros->p1;
    if (strcmp(nombre_registro, "P2") == 0) return &registros->p2;
    if (strcmp(nombre_registro, "P3") == 0) return &registros->p3;
    if (strcmp(nombre_registro, "P4") == 0) return &registros->p4;
    if (strcmp(nombre_registro, "P5") == 0) return &registros->p5;
    if (strcmp(nombre_registro, "AX") == 0) return &registros->ax;
    if (strcmp(nombre_registro, "BX") == 0) return &registros->bx;
    if (strcmp(nombre_registro, "CX") == 0) return &registros->cx;
    if (strcmp(nombre_registro, "DX") == 0) return &registros->dx;
    if (strcmp(nombre_registro, "E1") == 0) return &registros->e1;
    if (strcmp(nombre_registro, "E2") == 0) return &registros->e2;
    if (strcmp(nombre_registro, "E3") == 0) return &registros->e3;
    return NULL; 
}