#ifndef UTILS_FRAGMENTOS_H_
#define UTILS_FRAGMENTOS_H_

#include <utils/base.h>

typedef struct {
    uint32_t direccion_fisica;
    uint32_t tamanio;
} t_fragmento_fisico;

uint32_t tam_total_fragmentos(t_list *fragmentos);

#endif