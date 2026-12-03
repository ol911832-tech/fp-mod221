// @seccion ajustes | Ajustes del editor (valores que cambias en el panel)
// @explica Aqui estan todos los valores que el panel del juego deja cambiar: colores, grosores,
// @explica posiciones y las reglas de medicion. Los numeros de aqui son los de fabrica (v0.42.14).
// @explica Si cambias un numero de fabrica aqui, "Restaurar" volvera a ese numero nuevo.
#pragma once
#include <Geode/Geode.hpp>
#include <string>
#include <vector>

using namespace geode::prelude;

// Valores que se pueden cambiar desde el editor del juego. Los de fabrica son exactamente los de la
// v0.42.14: si no se toca nada, el mod mide y dibuja igual que esa version.
struct Tun {
	// --- Trayectoria (solo el dibujo) ---
	float trajSeg = 1.f;         // largo del camino, en segundos
	float trajGrosor = 0.9f;     // grosor de la linea
	ccColor4F colMant = {0.25f, 1.f, 0.25f, 1.f};  // camino si mantienes / haces click
	ccColor4F colSolt = {0.f, 0.62f, 0.28f, 1.f};  // camino si sueltas
	bool trajCajas = true;       // dibujar la caja donde moririas
	float cajaGrosor = 1.2f;
	ccColor4F colCaja = {1.f, 0.15f, 0.15f, 1.f};
	ccColor4F colInterior = {0.2f, 0.35f, 1.f, 1.f};
	float interiorFrac = 0.15f;  // tamano de la caja interior (azul), fraccion de la roja
	float cajaEscala = 1.f;      // tamano de la caja dibujada (no cambia la medicion)
	bool trajAlt = true;         // desde el choque, dibujar tambien el camino con el input contrario
	float trajOpac = 1.f;
	float trajOffX = 0.f, trajOffY = 0.f; // mover el dibujo
	bool trajMarcas = false;     // puntitos cada X frames sobre el camino
	float trajMarcaCada = 1.f;
	bool trajFrameMuerte = false; // escribir junto a la caja roja en que frame pierde

	// --- Circulos de cada click ---
	float ringRadio = 9.f, ringGrosor = 1.6f;
	float ringTexto = 0.32f, ringTextoX = -12.f, ringTextoY = 0.f;
	float ringOffX = 0.f, ringOffY = 0.f;
	ccColor3B bucketCol[9] = {
		{255, 90, 150}, {255, 80, 60}, {255, 160, 50}, {255, 235, 60}, {90, 230, 90},
		{90, 230, 255}, {90, 160, 255}, {130, 110, 255}, {190, 120, 255}
	};

	// --- Textos en pantalla ---
	float cntX = 6.f, cntArriba = 14.f, cntEscala = 0.42f, cntFila = 17.f; // contador arriba a la izquierda
	float notaDer = 10.f, notaArriba = 48.f, notaEscala = 0.45f;          // "Puede ser FP de 1 a 3"
	float pctX = 6.f, pctY = 27.f, pctEscala = 0.42f;                      // porcentaje y precision

	// --- Medicion (base; las reglas pueden cambiarlo por vehiculo) ---
	bool rescate = false;        // la regla de fabrica lo enciende en el wave
	int rescateFr = 10;          // margen del rescate, en frames
	bool islas = false;          // la regla de fabrica lo enciende siempre
	float hitMul[8] = {1.f, 1.f, 1.f, 1.f, 1.f, 1.f, 1.f, 1.f}; // hitbox para medir, por vehiculo

	// --- Frame perfect (pestana "Frame perfect") ---
	bool fpMostrar = false;      // mostrar el contador "Frame perfect: N" y el aro dorado
};

// Lo que cambian las reglas para un vehiculo / tamano / momento concretos.
struct TunEff {
	bool rescate = false;
	int rescateFr = 10;
	bool islas = false;
	float hitMed = 1.f;
	float cajaEscala = 1.f;
	float trajGrosor = 0.9f;
	ccColor4F colMant{}, colSolt{};
	bool trajCajas = true;
	float trajSeg = 1.f;
	bool trajAlt = true;
	// que cuenta como frame perfect (por vehiculo con las reglas "FP: ...")
	float fpUmbral = 1.f;        // ventana de hasta X frames = frame perfect
	bool contarSoltar = true;    // contar los soltar (si su momento importa)
	float ocultarMas = 0.f;      // 0 = no; si no, ocultar clicks con mas de X frames
	bool falloPinchos = true, falloBloques = true, falloLimite = true, falloRampas = true;
	int aguante = 0;             // frames extra que el click tiene que aguantar despues de tu siguiente click
	// como se mueve y donde pierde el camino de prueba
	float hbAncho = 1.f, hbAlto = 1.f; // hitbox: ancho y alto (x1 = la del juego)
	float hbX = 0.f, hbY = 0.f;        // hitbox: mover (unidades del nivel)
	float gracia = 0.f;          // frames seguidos chocando para contar como perder (0 = al primer toque)
	float inicio = 0.f;          // el dibujo empieza con el click X frames mas tarde (solo el dibujo)
	bool soloDibujo = false;     // hitbox y gracia solo en el dibujo, no al medir
};

// --- Reglas (bloques) ---
enum RVar { RV_SIEMPRE = 0, RV_VEHICULO, RV_TAMANO, RV_MOMENTO, RV_COUNT };
enum RPar {
	RP_RESCATE = 0, RP_RESCATE_FR, RP_ISLAS, RP_HITMED, RP_CAJA_ESC, RP_GROSOR,
	RP_COL_MANT, RP_COL_SOLT, RP_CAJAS, RP_LARGO, RP_ALT,
	RP_FP_UMBRAL, RP_SOLTAR, RP_OCULTAR, RP_F_PINCHOS, RP_F_BLOQUES, RP_F_LIMITE, RP_F_RAMPAS, RP_AGUANTE,
	RP_HB_ANCHO, RP_HB_ALTO, RP_HB_X, RP_HB_Y, RP_GRACIA, RP_INICIO, RP_SOLO_DIBUJO,
	RP_COUNT
};
struct RCond { int var = RV_SIEMPRE; bool neg = false; int val = 0; };
struct RAct { int par = RP_RESCATE; float num = 1.f; ccColor4B col = {255, 255, 255, 255}; };
struct Rule {
	bool on = true;
	bool fabrica = false;
	std::string titulo;
	std::vector<RCond> conds;
	std::vector<RAct> acts;
};

namespace tun {
	Tun& base();
	std::vector<Rule>& rules();
	// 0 = al medir, 1 = al dibujar la trayectoria
	const TunEff& eff(int mode, bool mini, int phase);
	void changed();             // tras cualquier cambio: guarda y lo aplica
	void touch();               // aplica sin guardar (mientras arrastras un deslizador)
	void load();
	void save();
	void resetFactory();        // valores y reglas de la v0.42.14
	std::vector<Rule> factoryRules();

	// perfiles guardados
	std::vector<std::string> profiles();
	bool saveProfile(std::string const& name);
	bool loadProfile(std::string const& name);
	void deleteProfile(std::string const& name);

	// textos para el editor de bloques
	const char* varName(int var);
	int varCount(int var);      // cuantos valores tiene (0 = ninguno)
	const char* varValue(int var, int val);
	const char* varHelp(int var);
	const char* parName(int par);
	const char* parHelp(int par);
	int parKind(int par);       // 0 = si/no, 1 = numero, 2 = color
	void parRange(int par, float& lo, float& hi, float& step);
	std::string ruleSentence(Rule const& r);
	std::string actValue(RAct const& a);
	// valor de un parametro tal como queda para un vehiculo (para la pestana "Frame perfect")
	float effNum(TunEff const& e, int par);
	// regla automatica "FP: <vehiculo>" (size: 0 normal, 1 mini, -1 ambos); la crea si no existe
	Rule* fpRule(int mode, int size, bool create);
	void fpSet(int mode, int size, int par, float num);
	void fpClear(int mode, int size);
	bool fpGet(int mode, int size, int par, float& out); // si esa regla ya lo cambia
	void fpUnset(int mode, int size, int par);           // quita ese cambio de la regla
	const char* vehName(int mode);
}

// En main.cpp: vuelve a colocar los textos y redibuja la trayectoria con los ajustes nuevos.
void fpRefreshVisuals();
// En main.cpp: posiciones en pantalla de los elementos movibles (para el modo "mover").
void fpMoveSample(bool on);
// En editor.cpp
void fpOpenEditor();
