/* SPDX-License-Identifier: GPL-3.0-only WITH GPL-3.0-linking-exception */
/* BRUMA: no lugar dos 128 programas DX7 de fabrica, os quatro timbres dela.
 * Um Program Change recebido por MIDI escolhe entre eles, em roda. */
#include "bruma.h"
#include "fm_patch.h"

/* Montados uma vez na partida, antes do audio; depois so se le a SRAM. */
static uint8_t factory_raw[BR_VOICES][128];
static unsigned factory_ready;
FM1_DSP_CODE const uint8_t *groove_fm_factory_raw(unsigned program)
{
    if (!factory_ready) {
        for (unsigned i = 0; i < BR_VOICES; ++i) {
            uint8_t patch[156];
            br_voice(i, patch);
            groove_fm_pack(factory_raw[i], patch);
        }
        factory_ready = 1;
    }
    return factory_raw[program % BR_VOICES];
}
FM1_DSP_CODE void groove_fm_factory(uint8_t p[156], unsigned program)
{
    groove_fm_unpack(p, groove_fm_factory_raw(program));
}
