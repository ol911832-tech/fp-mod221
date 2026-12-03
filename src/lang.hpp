// Idioma de los textos del mod. Los textos estan escritos en espanol en el codigo; TR() devuelve
// su traduccion cuando el idioma elegido es ingles (y el mismo texto si no hay traduccion).
#pragma once
#include <Geode/Geode.hpp>
#include <atomic>
#include <string_view>
#include <unordered_map>

inline std::atomic<bool> gLangEnglish{false};

inline void langReload() {
	// v0.55.0: el idioma se elige en el panel del mod (boton ES / EN). De fabrica, espanol.
	gLangEnglish = geode::Mod::get()->getSavedValue<bool>("lang-en", false);
}
// v0.55.0: textos nuevos con su traduccion al lado
inline const char* TL(const char* es, const char* en) { return gLangEnglish.load(std::memory_order_relaxed) ? en : es; }

inline const char* TR(const char* text) {
	if (!text || !gLangEnglish.load(std::memory_order_relaxed)) return text;
	struct Pair { const char* es; const char* en; };
	static const Pair kPairs[] = {
#include "lang_table.inc"
	};
	static const std::unordered_map<std::string_view, const char*> map = [] {
		std::unordered_map<std::string_view, const char*> m;
		for (auto& p : kPairs) m.emplace(p.es, p.en);
		return m;
	}();
	auto it = map.find(text);
	return it == map.end() ? text : it->second;
}
