#pragma once
#include "base.h"

typedef struct {
    void *stream;
    uint32_t offset; //posicion actual buffer (inica en 0)
    uint32_t size; //tamañ de la reserva de mem del stream
} Buffer;

void crear_buffer(Buffer *buffer);
void destruir_buffer(Buffer *buffer);

//agrega un stream de datos al buffer en la posición actual y avanza el offset
void buffer_agregar(Buffer *buffer, const void *data, uint32_t size);
void buffer_leer(Buffer *buffer, void *data, uint32_t size);


void buffer_agregar_string(Buffer *buffer, const char *string);
char *buffer_leer_string(Buffer *buffer);

void buffer_agregar_uint32(Buffer *buffer, uint32_t data);
uint32_t buffer_leer_uint32(Buffer *buffer);

void buffer_agregar_uint8(Buffer *buffer, uint8_t data);
uint8_t buffer_leer_uint8(Buffer *buffer);

void buffer_agregar_fragmentos(Buffer *buffer, t_list *fragmentos);
t_list *buffer_leer_fragmentos(Buffer *buffer);

//creo que se entiende por si solo, igual es la base de todo, si no entienden por ultima consulten
//en el grupo y le muestro con diagrama