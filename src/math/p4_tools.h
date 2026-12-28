#pragma once

// Outils de la phase 4 (appelés par phase4Run, rapport déjà ouvert).
#include "math/p4_common.h"

namespace lw::math::p4 {

void toolTriangle(const char* const fields[kMaxFields]);  // côtés ; angles ; Thalès
void toolTrigo(const char* input);
void toolVectors(const char* const fields[kMaxFields]);

}  // namespace lw::math::p4
