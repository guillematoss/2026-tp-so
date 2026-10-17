#include "fragmentos.h"

uint32_t tam_total_fragmentos(t_list *fragmentos) {
    uint32_t tamanio = 0;
    for (int i = 0; i < list_size(fragmentos); i++) {
        t_fragmento_fisico *f = list_get(fragmentos, i);
        tamanio += f->tamanio;  
    }
    return tamanio;
}