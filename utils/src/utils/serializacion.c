#include "serializacion.h"

void crear_buffer(Buffer *buffer) { //obviamente se debe de inicializar
    buffer->stream = NULL;
    buffer->offset = 0;
    buffer->size = 0;
}

void destruir_buffer(Buffer *buffer) {
    free(buffer->stream);
    if (buffer->offset < buffer->size)
        log_warning(logger,
                "No se usó todo el contenido del paquete (offset=%u, size=%u)",
                buffer->offset, buffer->size);

    //lucas(28/8): nombre engañoso perp en realidad pone todo en 0, igual se entiende creo
    crear_buffer(buffer);
}

void buffer_agregar(Buffer *restrict buffer, const void *restrict data, uint32_t size) {
    buffer->size += size;
    buffer->stream = realloc(buffer->stream, buffer->size);
    if (!buffer->stream) {
        log_perror(__FUNCTION__, "realloc");
        abort();
    }

    memcpy(buffer->stream + buffer->offset, data, size);
    buffer->offset += size;
}

void buffer_leer(Buffer *restrict buffer, void *restrict data, uint32_t size) {
    if (buffer->offset + size > buffer->size)
        log_error(logger, "%s: leyendo fuera de límites (se vienen SEGFAULTs o datos corruptos!)", __FUNCTION__);
    memcpy(data, buffer->stream + buffer->offset, size);
    buffer->offset += size;
}

void buffer_agregar_string(Buffer *buffer, const char *string) {
    uint32_t length;
    if (string == NULL)
        length = 0;
    else
        length = strlen(string);

    buffer_agregar(buffer, &length, sizeof(length));
    buffer_agregar(buffer, string, length);
}

char *buffer_leer_string(Buffer *restrict buffer) {
    uint32_t length;
    buffer_leer(buffer, &length, sizeof(length));

    // +1 para reservar el '\0'
    char *string = malloc(length+1);
    if (!string) {
        log_perror(__FUNCTION__, "malloc");
        abort();
    }
    buffer_leer(buffer, string, length);
    // No confío en el emisor y le agrego el '\0' yo mismo :P
    string[length] = '\0';
    return string;
}

void buffer_agregar_uint32(Buffer *buffer, uint32_t data) {
    buffer_agregar(buffer, &data, sizeof(data));
}

uint32_t buffer_leer_uint32(Buffer *buffer) {
    uint32_t data;
    buffer_leer(buffer, &data, sizeof(data));
    return data;
}

void buffer_agregar_uint8(Buffer *buffer, uint8_t data) {
    buffer_agregar(buffer, &data, sizeof(data));
}

uint8_t buffer_leer_uint8(Buffer *buffer) {
    uint8_t data;
    buffer_leer(buffer, &data, sizeof(data));
    return data;
}