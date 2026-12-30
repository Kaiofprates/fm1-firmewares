/* SPDX-License-Identifier: GPL-3.0-only WITH GPL-3.0-linking-exception */
/* SULCO: quatro timbres FM feitos a mao (Rhodes, Violao, Flauta, Orgao). */
#include "sulco.h"
#include "fm_patch.h"

static uint8_t factory_raw[SU_VOICES][128];
static unsigned factory_ready;

FM1_DSP_CODE const uint8_t *groove_fm_factory_raw(unsigned program)
{
    if (!factory_ready) {
        for (unsigned i = 0; i < SU_VOICES; ++i) {
            uint8_t patch[156];
            su_voice(i, patch);
            groove_fm_pack(factory_raw[i], patch);
        }
        factory_ready = 1;
    }
    return factory_raw[program % SU_VOICES];
}

FM1_DSP_CODE void groove_fm_factory(uint8_t p[156], unsigned program)
{
    groove_fm_unpack(p, groove_fm_factory_raw(program));
}
