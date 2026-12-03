// @seccion comparar | Comparar con Mega Hack (pestana "Comparar")
// @explica Guarda los frames que te da Mega Hack en algunos clicks, vuelve a medir solo esos clicks y
// @explica busca solo el ajuste (aguantar extra, hitbox...) que deja mas clicks iguales a Mega Hack.
#pragma once
#include <Geode/Geode.hpp>
#include <set>
#include <string>
#include <vector>

using namespace geode::prelude;

struct CmpEntry {
	size_t idx = 0;        // numero del input en la macro
	uint32_t tick = 0;     // su tick (para saber si la macro sigue siendo la misma)
	int mode = 0;          // vehiculo (0 cubo ... 7 swing)
	bool mini = false;
	bool down = true;      // click o soltar
	double mh = 0.0;       // lo que marca Mega Hack, en frames
	// lo que marca el mod (se llena al medir)
	bool modOk = false, modCapped = false;
	double mod = 0.0;
};

struct CmpSweepRow { float val = 0.f; int iguales = 0, total = 0; double error = 0.0; };

namespace cmp {
	std::vector<CmpEntry>& list();
	void load();                       // las del nivel abierto
	void save();
	void refreshMod();                 // copia la medida actual del mod a cada fila
	// anade el click donde estas (o el ultimo que se mostro). Devuelve "" si fue bien, o el motivo.
	std::string addCurrent(double mh);
	void remove(size_t i);
	bool matches(CmpEntry const& e);   // iguales (con tolerancia)
	double tolerance();

	// volver a medir solo esos clicks (todas si `only` esta vacio). Devuelve "" o el motivo.
	std::string measure(std::vector<size_t> const& only = {});
	// probar varios valores de un ajuste en un vehiculo y quedarse con el que mas clicks iguala
	std::string sweep(int mode, int size, int par, std::vector<float> const& values);
	bool busy();
	std::string status();
	// resultado de la ultima busqueda
	std::vector<CmpSweepRow> const& sweepRows();
	int sweepPar();
	int sweepMode();
	int sweepSize();
	float sweepBest();                 // valor con mas clicks iguales (NAN si no hay)
	float sweepBefore();               // valor que tenia antes de buscar

	// lo llama main.cpp al terminar cada analisis
	void onAnalysisDone(bool complete);
	bool skipSave();                   // mientras se busca, no se guardan las medidas de prueba en la macro
	bool running();                    // hay una medida de comparacion en curso
}

// ---- en main.cpp ----
size_t fpMacroSize();
uint32_t fpInputTick(size_t i);
bool fpInputDown(size_t i);
bool fpResultOf(size_t i, double& win, bool& capped, bool& measured);
int fpCurrentClick();                  // -1 si no hay
int fpLevelId();
int fpMacroDiv();                      // 10 si la macro es a 2400
bool fpCanAnalyze(std::string& why);
void fpArmOnly(std::set<size_t> const& idx); // prepara el analisis de solo esos inputs
void fpResumeToAnalyze();              // cierra la pausa para que empiece
void fpStashResults();
void fpRestoreResults();
void fpPauseAndOpen(int tab);          // pausa el juego y abre el editor en esa pestana
void fpOpenEditorTab(int tab);
