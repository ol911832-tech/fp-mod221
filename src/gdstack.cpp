#define WIN32_LEAN_AND_MEAN
#include <Windows.h>
#include <string>
#include <cstdio>
#include <cstdint>

// Direcciones (relativas a GeometryDash.exe) de quien llamo. El recorrido normal de la pila no pasa por
// los ganchos de Geode, asi que se busca en la pila cualquier direccion de vuelta valida dentro del juego
// (justo despues de una instruccion call).
static uintptr_t s_base = 0, s_textLo = 0, s_textHi = 0;

static void initRange() {
	if (s_base) return;
	HMODULE m = GetModuleHandleW(nullptr);
	s_base = reinterpret_cast<uintptr_t>(m);
	auto dos = reinterpret_cast<IMAGE_DOS_HEADER*>(m);
	auto nt = reinterpret_cast<IMAGE_NT_HEADERS*>(s_base + dos->e_lfanew);
	auto sec = IMAGE_FIRST_SECTION(nt);
	for (unsigned i = 0; i < nt->FileHeader.NumberOfSections; i++) {
		if (sec[i].Characteristics & IMAGE_SCN_MEM_EXECUTE) {
			s_textLo = s_base + sec[i].VirtualAddress;
			s_textHi = s_textLo + sec[i].Misc.VirtualSize;
			break;
		}
	}
}

static bool afterCall(uintptr_t a) {
	if (a < s_textLo + 8 || a >= s_textHi) return false;
	const uint8_t* p = reinterpret_cast<const uint8_t*>(a);
	if (p[-5] == 0xE8) return true;                         // call rel32
	if (p[-6] == 0xFF && (p[-5] & 0x38) == 0x10) return true; // call [rip+x] / [reg+disp32]
	if (p[-3] == 0xFF && (p[-2] & 0x38) == 0x10) return true; // call [reg+disp8]
	if (p[-2] == 0xFF && (p[-1] & 0x38) == 0x10) return true; // call reg / [reg]
	if (p[-7] == 0xFF && (p[-6] & 0x38) == 0x10) return true; // call [reg+reg*s+disp32]
	if (p[-4] == 0xFF && (p[-3] & 0x38) == 0x10) return true; // call [reg+reg*s+disp8]
	return false;
}

std::string dbgGdStack(int maxFrames) {
	initRange();
	volatile uintptr_t marker = 0;
	const uintptr_t* sp = reinterpret_cast<const uintptr_t*>(const_cast<uintptr_t*>(&marker));
	std::string s;
	int k = 0;
	for (int i = 0; i < 1600 && k < maxFrames; i++) {
		const uintptr_t v = sp[i];
		if (!afterCall(v)) continue;
		char buf[32];
		std::snprintf(buf, sizeof(buf), "%s0x%llx", k ? " " : "", static_cast<unsigned long long>(v - s_base));
		s += buf;
		k++;
	}
	return s.empty() ? std::string("?") : s;
}

uintptr_t dbgGdBase() { initRange(); return s_base; }
