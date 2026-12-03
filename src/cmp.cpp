// @seccion comparar-logica | Comparar con Mega Hack: guardar, medir y buscar ajuste
// @explica Las comparaciones se guardan por nivel en "comparar-<id>.txt" (carpeta de guardado del mod).
// @explica "Volver a medir" analiza solo esos clicks. "Buscar" repite eso con cada valor del ajuste y
// @explica al final deja el ajuste como estaba y te muestra cual iguala mas clicks.
#include "cmp.hpp"
#include "toast.hpp"
#include "lang.hpp"
#include "tun.hpp"
#include "fppath.hpp" // v0.61.14
#include <cmath>
#include <fstream>
#include <sstream>

namespace {
	std::vector<CmpEntry> g_list;
	int g_levelLoaded = -2;

	enum class Run { None, Measure, Sweep };
	Run g_run = Run::None;
	// busqueda
	int g_sMode = 0, g_sSize = -1, g_sPar = 0;
	std::vector<float> g_sVals;
	size_t g_sStep = 0;
	bool g_sHad = false;
	float g_sOrig = 0.f, g_sBefore = 0.f;
	std::vector<CmpSweepRow> g_rows;
	std::set<size_t> g_sIdx; // inputs que se miden en la busqueda

	std::filesystem::path fileFor(int level) {
		return fpp::saveDir() / fmt::format("comparar-{}.txt", level);
	}

	std::set<size_t> idxOf(std::vector<size_t> const& only, int mode = -1, int size = -1) {
		std::set<size_t> s;
		for (size_t i = 0; i < g_list.size(); i++) {
			if (!only.empty() && std::find(only.begin(), only.end(), i) == only.end()) continue;
			auto& e = g_list[i];
			if (mode >= 0 && e.mode != mode) continue;
			if (size >= 0 && (e.mini ? 1 : 0) != size) continue;
			if (e.idx < fpMacroSize() && fpInputTick(e.idx) == e.tick) s.insert(e.idx);
		}
		return s;
	}

	void scoreInto(CmpSweepRow& row) {
		row.iguales = 0; row.total = 0; row.error = 0.0;
		for (auto& e : g_list) {
			if (!g_sIdx.count(e.idx)) continue;
			row.total++;
			if (!e.modOk) { row.error += 30.0; continue; }
			if (cmp::matches(e)) row.iguales++;
			row.error += std::abs((e.modCapped ? 30.0 : e.mod) - e.mh);
		}
	}

	void restoreSweepValue() {
		if (g_sHad) tun::fpSet(g_sMode, g_sSize, g_sPar, g_sOrig);
		else tun::fpUnset(g_sMode, g_sSize, g_sPar);
	}

	bool startRun(std::set<size_t> const& idx) {
		if (idx.empty()) return false;
		fpArmOnly(idx);
		return true;
	}
}

namespace cmp {
	std::vector<CmpEntry>& list() { load(); return g_list; }

	double tolerance() { return 0.15; }
	bool matches(CmpEntry const& e) {
		if (!e.modOk) return false;
		if (e.modCapped) return e.mh >= 30.0 - 1e-6;
		return std::abs(e.mod - e.mh) <= tolerance() + 1e-6;
	}

	void load() {
		const int lv = fpLevelId();
		if (lv == g_levelLoaded) return;
		g_levelLoaded = lv;
		g_list.clear();
		std::ifstream f(fileFor(lv));
		std::string line;
		while (std::getline(f, line)) {
			if (line.empty() || line[0] == '#') continue;
			std::istringstream in(line);
			CmpEntry e; int mini = 0, down = 1;
			if (in >> e.idx >> e.tick >> e.mode >> mini >> down >> e.mh) {
				e.mini = mini != 0; e.down = down != 0;
				e.mode = std::clamp(e.mode, 0, 7);
				g_list.push_back(e);
			}
		}
		refreshMod();
	}

	void save() {
		std::error_code ec;
		std::filesystem::create_directories(fpp::saveDir(), ec);
		std::ofstream f(fileFor(fpLevelId()));
		f << "# input tick vehiculo mini click megahack\n";
		for (auto& e : g_list) f << e.idx << " " << e.tick << " " << e.mode << " " << (e.mini ? 1 : 0) << " " << (e.down ? 1 : 0) << " " << e.mh << "\n";
	}

	void refreshMod() {
		for (auto& e : g_list) {
			double w = 0.0; bool cap = false, meas = false;
			if (e.idx < fpMacroSize() && fpInputTick(e.idx) == e.tick && fpResultOf(e.idx, w, cap, meas)) {
				e.modOk = meas; e.mod = w; e.modCapped = cap;
			} else {
				e.modOk = false;
			}
		}
	}

	std::string addCurrent(double mh) {
		load();
		const int idx = fpCurrentClick();
		if (idx < 0) return "No encuentro el click: reproduce la macro y pausa justo despues del click.";
		CmpEntry e;
		e.idx = static_cast<size_t>(idx);
		e.tick = fpInputTick(e.idx);
		e.down = fpInputDown(e.idx);
		e.mh = mh;
		if (auto pl = PlayLayer::get(); pl && pl->m_player1) {
			auto p = pl->m_player1;
			e.mode = p->m_isShip ? 1 : p->m_isBird ? 2 : p->m_isBall ? 3 : p->m_isDart ? 4 : p->m_isRobot ? 5 : p->m_isSpider ? 6 : p->m_isSwing ? 7 : 0;
			e.mini = p->m_vehicleSize < 1.f;
		}
		bool replaced = false;
		for (auto& o : g_list) if (o.idx == e.idx && o.tick == e.tick) { o.mh = e.mh; replaced = true; }
		if (!replaced) g_list.push_back(e);
		std::sort(g_list.begin(), g_list.end(), [](CmpEntry const& a, CmpEntry const& b) { return a.idx < b.idx; });
		refreshMod();
		save();
		return "";
	}

	void remove(size_t i) {
		load();
		if (i < g_list.size()) g_list.erase(g_list.begin() + i);
		save();
	}

	bool busy() { return g_run != Run::None; }
	bool running() { return g_run != Run::None; }
	bool skipSave() { return g_run == Run::Sweep; }

	std::string status() {
		if (g_run == Run::Measure) return "Midiendo los clicks de la lista...";
		if (g_run == Run::Sweep && g_sStep < g_sVals.size())
			return fmt::format("Buscando {} {}/{}: {}", tun::parName(g_sPar), g_sStep + 1, g_sVals.size(), g_sVals[g_sStep]);
		return "";
	}

	std::string measure(std::vector<size_t> const& only) {
		load();
		std::string why;
		if (busy()) return "Ya hay una medida en curso.";
		if (!fpCanAnalyze(why)) return why;
		auto idx = idxOf(only);
		if (idx.empty()) return "No hay clicks de la lista que coincidan con esta macro.";
		g_run = Run::Measure;
		startRun(idx);
		fpResumeToAnalyze();
		return "";
	}

	std::string sweep(int mode, int size, int par, std::vector<float> const& values) {
		load();
		std::string why;
		if (busy()) return "Ya hay una medida en curso.";
		if (values.empty()) return "Sin valores para probar.";
		if (!fpCanAnalyze(why)) return why;
		g_sIdx = idxOf({}, mode, size);
		if (g_sIdx.empty()) return fmt::format("No hay clicks de {}{} en la lista: anade alguno primero.", tun::vehName(mode), size == 1 ? " mini" : size == 0 ? " normal" : "");
		g_sMode = mode; g_sSize = size; g_sPar = par; g_sVals = values; g_sStep = 0;
		g_sHad = tun::fpGet(mode, size, par, g_sOrig);
		g_sBefore = tun::effNum(tun::eff(mode, size == 1, 0), par);
		g_rows.clear();
		fpStashResults();
		g_run = Run::Sweep;
		tun::fpSet(g_sMode, g_sSize, g_sPar, g_sVals[0]);
		startRun(g_sIdx);
		fpResumeToAnalyze();
		return "";
	}

	std::vector<CmpSweepRow> const& sweepRows() { return g_rows; }
	int sweepPar() { return g_sPar; }
	int sweepMode() { return g_sMode; }
	int sweepSize() { return g_sSize; }
	float sweepBefore() { return g_sBefore; }
	float sweepBest() {
		float best = NAN; int bi = -1; double be = 1e18;
		for (auto& r : g_rows) {
			if (r.iguales > bi || (r.iguales == bi && r.error < be)) { bi = r.iguales; be = r.error; best = r.val; }
		}
		return best;
	}

	void onAnalysisDone(bool complete) {
		if (g_run == Run::None) return;
		refreshMod();
		if (g_run == Run::Measure) {
			g_run = Run::None;
			fpPauseAndOpen(5);
			if (!complete) fptoast::show(TL("Medida cancelada", "Measurement cancelled"), NotificationIcon::Info, 2.f);
			return;
		}
		// busqueda
		if (!complete) {
			g_run = Run::None;
			restoreSweepValue();
			fpRestoreResults();
			refreshMod();
			fptoast::show(TL("Búsqueda cancelada: el ajuste quedó como estaba", "Search cancelled: the setting was left as it was"), NotificationIcon::Info, 3.f);
			return;
		}
		CmpSweepRow row;
		row.val = g_sVals[g_sStep];
		scoreInto(row);
		g_rows.push_back(row);
		g_sStep++;
		if (g_sStep < g_sVals.size()) {
			tun::fpSet(g_sMode, g_sSize, g_sPar, g_sVals[g_sStep]);
			startRun(g_sIdx); // el analisis siguiente empieza solo
			return;
		}
		g_run = Run::None;
		restoreSweepValue();
		fpRestoreResults();
		refreshMod();
		fpPauseAndOpen(5);
	}
}
