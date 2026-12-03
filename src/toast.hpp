// v0.56.0: avisos del mod (arriba a la derecha, con icono, entran y salen deslizandose). Los usan main.cpp (FpNote),
// editor.cpp y cmp.cpp.
#pragma once
#include <Geode/Geode.hpp>
#include <string>

namespace fptoast {
// icon: Success (listo), Info, Warning (aviso), Error. secs: lo minimo que se queda (se alarga con el texto).
void show(std::string text, geode::NotificationIcon icon = geode::NotificationIcon::Info, float secs = 3.f);
}
