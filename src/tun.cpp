// @seccion ajustes-guardar | Guardar, cargar y aplicar los ajustes y las reglas
// @explica Aqui se guardan los ajustes en "ajustes.txt" (carpeta de guardado del mod) y se
// @explica calculan las reglas: para cada vehiculo, tamano y momento se aplican, en orden, las
// @explica reglas encendidas cuyas condiciones se cumplen.
#include "tun.hpp"
#include "fppath.hpp" // v0.61.14
#include <array>
#include <fstream>
#include <sstream>
#include <functional>

namespace {
	Tun g_base;
	std::vector<Rule> g_rules;
	int g_version = 1;
	struct Cache { int ver = 0; TunEff v; };
	std::array<Cache, 32> g_cache;

	// Recorre todos los campos de Tun con su nombre (para guardar y cargar).
	void visit(Tun& t,
		std::function<void(const char*, float&)> f,
		std::function<void(const char*, bool&)> b,
		std::function<void(const char*, int&)> i,
		std::function<void(const char*, ccColor4F&)> c4,
		std::function<void(const char*, ccColor3B&)> c3) {
		f("trayectoria_segundos", t.trajSeg);
		f("trayectoria_grosor", t.trajGrosor);
		c4("color_mantener", t.colMant);
		c4("color_soltar", t.colSolt);
		b("cajas_de_choque", t.trajCajas);
		f("caja_grosor", t.cajaGrosor);
		c4("color_caja", t.colCaja);
		c4("color_caja_interior", t.colInterior);
		f("caja_interior_tamano", t.interiorFrac);
		f("caja_escala_dibujo", t.cajaEscala);
		b("camino_contrario", t.trajAlt);
		f("trayectoria_opacidad", t.trajOpac);
		f("trayectoria_mover_x", t.trajOffX);
		f("trayectoria_mover_y", t.trajOffY);
		b("trayectoria_marcas", t.trajMarcas);
		f("trayectoria_marca_cada", t.trajMarcaCada);
		b("trayectoria_frame_muerte", t.trajFrameMuerte);
		f("circulo_radio", t.ringRadio);
		f("circulo_grosor", t.ringGrosor);
		f("circulo_texto_tamano", t.ringTexto);
		f("circulo_texto_x", t.ringTextoX);
		f("circulo_texto_y", t.ringTextoY);
		f("circulo_mover_x", t.ringOffX);
		f("circulo_mover_y", t.ringOffY);
		for (int k = 0; k < 9; k++) {
			static const char* n[9] = {"color_0_1", "color_1_2", "color_2_3", "color_3_4", "color_4_5", "color_5_6", "color_6_8", "color_8_10", "color_10_mas"};
			c3(n[k], t.bucketCol[k]);
		}
		f("contador_x", t.cntX);
		f("contador_arriba", t.cntArriba);
		f("contador_tamano", t.cntEscala);
		f("contador_fila", t.cntFila);
		f("rango_derecha", t.notaDer);
		f("rango_arriba", t.notaArriba);
		f("rango_tamano", t.notaEscala);
		f("porcentaje_x", t.pctX);
		f("porcentaje_y", t.pctY);
		f("porcentaje_tamano", t.pctEscala);
		b("rescate", t.rescate);
		i("rescate_frames", t.rescateFr);
		b("sumar_islitas", t.islas);
		static const char* hv[8] = {"hitbox_medir_cubo", "hitbox_medir_nave", "hitbox_medir_ufo", "hitbox_medir_bola",
			"hitbox_medir_wave", "hitbox_medir_robot", "hitbox_medir_arana", "hitbox_medir_swing"};
		for (int k = 0; k < 8; k++) f(hv[k], t.hitMul[k]);
		b("contador_frame_perfect", t.fpMostrar);
	}

	std::string trim(std::string s) {
		while (!s.empty() && (s.back() == ' ' || s.back() == '\r' || s.back() == '\t')) s.pop_back();
		size_t a = 0;
		while (a < s.size() && (s[a] == ' ' || s[a] == '\t')) a++;
		return s.substr(a);
	}

	std::string writeAll(Tun& t, std::vector<Rule> const& rules) {
		std::ostringstream o;
		o << "# Ajustes del FP Counter. Se pueden cambiar aqui con el Bloc de notas o en el editor del juego.\n";
		o << "# Si un valor no se entiende, el mod usa el de fabrica.\n\n";
		visit(t,
			[&](const char* n, float& v) { o << n << " = " << v << "\n"; },
			[&](const char* n, bool& v) { o << n << " = " << (v ? "si" : "no") << "\n"; },
			[&](const char* n, int& v) { o << n << " = " << v << "\n"; },
			[&](const char* n, ccColor4F& v) { o << n << " = " << (int)std::lround(v.r * 255) << "," << (int)std::lround(v.g * 255) << "," << (int)std::lround(v.b * 255) << "," << (int)std::lround(v.a * 255) << "\n"; },
			[&](const char* n, ccColor3B& v) { o << n << " = " << (int)v.r << "," << (int)v.g << "," << (int)v.b << "\n"; });
		for (auto& r : rules) {
			o << "\n[regla]\n";
			o << "encendida = " << (r.on ? "si" : "no") << "\n";
			o << "de_fabrica = " << (r.fabrica ? "si" : "no") << "\n";
			o << "titulo = " << r.titulo << "\n";
			for (auto& c : r.conds) o << "si = " << c.var << " " << (c.neg ? 1 : 0) << " " << c.val << "\n";
			for (auto& a : r.acts) o << "haz = " << a.par << " " << a.num << " " << (int)a.col.r << " " << (int)a.col.g << " " << (int)a.col.b << " " << (int)a.col.a << "\n";
		}
		return o.str();
	}

	bool parseColor(std::string const& s, int out[4], int n) {
		std::istringstream in(s);
		std::string part;
		int k = 0;
		while (std::getline(in, part, ',') && k < n) {
			try { out[k++] = std::clamp(std::stoi(trim(part)), 0, 255); } catch (...) { return false; }
		}
		return k == n || (n == 4 && k == 3);
	}

	void readAll(std::string const& text, Tun& t, std::vector<Rule>& rules, bool& hadRules) {
		std::istringstream in(text);
		std::string line;
		Rule* cur = nullptr;
		hadRules = false;
		while (std::getline(in, line)) {
			line = trim(line);
			if (line.empty() || line[0] == '#') continue;
			if (line == "[regla]") { rules.push_back({}); cur = &rules.back(); cur->conds.clear(); hadRules = true; continue; }
			auto eq = line.find('=');
			if (eq == std::string::npos) continue;
			std::string key = trim(line.substr(0, eq)), val = trim(line.substr(eq + 1));
			if (cur) {
				if (key == "encendida") cur->on = val == "si";
				else if (key == "de_fabrica") cur->fabrica = val == "si";
				else if (key == "titulo") cur->titulo = val;
				else if (key == "si") { std::istringstream v(val); RCond c; int ng = 0; if (v >> c.var >> ng >> c.val) { c.neg = ng != 0; if (c.var >= 0 && c.var < RV_COUNT) cur->conds.push_back(c); } }
				else if (key == "haz") {
					std::istringstream v(val); RAct a; int r = 255, g2 = 255, b = 255, al = 255;
					if (v >> a.par >> a.num) { v >> r >> g2 >> b >> al; a.col = {(GLubyte)std::clamp(r, 0, 255), (GLubyte)std::clamp(g2, 0, 255), (GLubyte)std::clamp(b, 0, 255), (GLubyte)std::clamp(al, 0, 255)}; if (a.par >= 0 && a.par < RP_COUNT) cur->acts.push_back(a); }
				}
				continue;
			}
			visit(t,
				[&](const char* n, float& v) { if (key == n) { try { float x = std::stof(val); if (std::isfinite(x)) v = x; } catch (...) {} } },
				[&](const char* n, bool& v) { if (key == n) { if (val == "si") v = true; else if (val == "no") v = false; } },
				[&](const char* n, int& v) { if (key == n) { try { v = std::stoi(val); } catch (...) {} } },
				[&](const char* n, ccColor4F& v) { if (key == n) { int c[4] = {0, 0, 0, 255}; if (parseColor(val, c, 4)) v = {c[0] / 255.f, c[1] / 255.f, c[2] / 255.f, c[3] / 255.f}; } },
				[&](const char* n, ccColor3B& v) { if (key == n) { int c[4] = {0, 0, 0, 255}; if (parseColor(val, c, 3)) v = {(GLubyte)c[0], (GLubyte)c[1], (GLubyte)c[2]}; } });
		}
	}

	// limites seguros: un numero raro no debe romper el mod
	void sanitize(Tun& t) {
		auto cl = [](float& v, float lo, float hi, float def) { if (!std::isfinite(v)) v = def; v = std::clamp(v, lo, hi); };
		Tun d;
		cl(t.trajSeg, 0.1f, 5.f, d.trajSeg);
		cl(t.trajGrosor, 0.05f, 6.f, d.trajGrosor);
		cl(t.cajaGrosor, 0.05f, 6.f, d.cajaGrosor);
		cl(t.interiorFrac, 0.f, 1.f, d.interiorFrac);
		cl(t.cajaEscala, 0.1f, 4.f, d.cajaEscala);
		cl(t.trajOpac, 0.f, 1.f, d.trajOpac);
		cl(t.trajMarcaCada, 0.1f, 30.f, d.trajMarcaCada);
		cl(t.ringRadio, 1.f, 60.f, d.ringRadio);
		cl(t.ringGrosor, 0.1f, 10.f, d.ringGrosor);
		cl(t.ringTexto, 0.05f, 2.f, d.ringTexto);
		cl(t.cntEscala, 0.05f, 2.f, d.cntEscala);
		cl(t.cntFila, 2.f, 80.f, d.cntFila);
		cl(t.notaEscala, 0.05f, 2.f, d.notaEscala);
		cl(t.pctEscala, 0.05f, 2.f, d.pctEscala);
		t.rescateFr = std::clamp(t.rescateFr, 1, 30);
		for (auto& h : t.hitMul) cl(h, 0.2f, 3.f, 1.f);
	}

	std::filesystem::path settingsFile() { return fpp::saveDir() / "ajustes.txt"; }
	std::filesystem::path profileDir() { return fpp::saveDir() / "perfiles"; }
}

namespace tun {
	Tun& base() { return g_base; }
	std::vector<Rule>& rules() { return g_rules; }

	std::vector<Rule> factoryRules() {
		std::vector<Rule> v;
		Rule a;
		a.fabrica = true;
		a.titulo = "Rescate del wave";
		a.conds.push_back({RV_VEHICULO, false, 4});
		a.acts.push_back({RP_RESCATE, 1.f});
		a.acts.push_back({RP_RESCATE_FR, 10.f});
		v.push_back(a);
		Rule b;
		b.fabrica = true;
		b.titulo = "Sumar islitas";
		b.conds.push_back({RV_SIEMPRE, false, 0});
		b.acts.push_back({RP_ISLAS, 1.f});
		v.push_back(b);
		return v;
	}

	const TunEff& eff(int mode, bool mini, int phase) {
		mode = std::clamp(mode, 0, 7);
		phase = phase ? 1 : 0;
		Cache& c = g_cache[mode * 4 + (mini ? 2 : 0) + phase];
		if (c.ver == g_version) return c.v;
		TunEff e;
		const Tun& t = g_base;
		e.rescate = t.rescate; e.rescateFr = t.rescateFr; e.islas = t.islas; e.hitMed = t.hitMul[mode];
		e.cajaEscala = t.cajaEscala; e.trajGrosor = t.trajGrosor; e.colMant = t.colMant; e.colSolt = t.colSolt;
		e.trajCajas = t.trajCajas; e.trajSeg = t.trajSeg; e.trajAlt = t.trajAlt;
		e.fpUmbral = 1.f; e.contarSoltar = true; e.ocultarMas = 0.f;
		e.falloPinchos = e.falloBloques = e.falloLimite = e.falloRampas = true; e.aguante = 0;
		e.hbAncho = e.hbAlto = 1.f; e.hbX = e.hbY = 0.f; e.gracia = 0.f; e.inicio = 0.f; e.soloDibujo = false;
		for (auto& r : g_rules) {
			if (!r.on) continue;
			bool ok = true;
			for (auto& cd : r.conds) {
				bool m = true;
				switch (cd.var) {
					case RV_SIEMPRE: m = true; break;
					case RV_VEHICULO: m = mode == cd.val; break;
					case RV_TAMANO: m = (mini ? 1 : 0) == cd.val; break;
					case RV_MOMENTO: m = phase == cd.val; break;
					default: m = false;
				}
				if (cd.var != RV_SIEMPRE && cd.neg) m = !m;
				if (!m) { ok = false; break; }
			}
			if (!ok) continue;
			for (auto& a : r.acts) {
				switch (a.par) {
					case RP_RESCATE: e.rescate = a.num != 0.f; break;
					case RP_RESCATE_FR: e.rescateFr = std::clamp(static_cast<int>(std::lround(a.num)), 1, 30); break;
					case RP_ISLAS: e.islas = a.num != 0.f; break;
					case RP_HITMED: e.hitMed = std::clamp(a.num, 0.2f, 3.f); break;
					case RP_CAJA_ESC: e.cajaEscala = std::clamp(a.num, 0.1f, 4.f); break;
					case RP_GROSOR: e.trajGrosor = std::clamp(a.num, 0.05f, 6.f); break;
					case RP_COL_MANT: e.colMant = {a.col.r / 255.f, a.col.g / 255.f, a.col.b / 255.f, a.col.a / 255.f}; break;
					case RP_COL_SOLT: e.colSolt = {a.col.r / 255.f, a.col.g / 255.f, a.col.b / 255.f, a.col.a / 255.f}; break;
					case RP_CAJAS: e.trajCajas = a.num != 0.f; break;
					case RP_LARGO: e.trajSeg = std::clamp(a.num, 0.1f, 5.f); break;
					case RP_ALT: e.trajAlt = a.num != 0.f; break;
					case RP_FP_UMBRAL: e.fpUmbral = std::clamp(a.num, 0.f, 30.f); break;
					case RP_SOLTAR: e.contarSoltar = a.num != 0.f; break;
					case RP_OCULTAR: e.ocultarMas = std::clamp(a.num, 0.f, 30.f); break;
					case RP_F_PINCHOS: e.falloPinchos = a.num != 0.f; break;
					case RP_F_BLOQUES: e.falloBloques = a.num != 0.f; break;
					case RP_F_LIMITE: e.falloLimite = a.num != 0.f; break;
					case RP_F_RAMPAS: e.falloRampas = a.num != 0.f; break;
					case RP_AGUANTE: e.aguante = std::clamp(static_cast<int>(std::lround(a.num)), 0, 30); break;
					case RP_HB_ANCHO: e.hbAncho = std::clamp(a.num, 0.2f, 3.f); break;
					case RP_HB_ALTO: e.hbAlto = std::clamp(a.num, 0.2f, 3.f); break;
					case RP_HB_X: e.hbX = std::clamp(a.num, -30.f, 30.f); break;
					case RP_HB_Y: e.hbY = std::clamp(a.num, -30.f, 30.f); break;
					case RP_GRACIA: e.gracia = std::clamp(a.num, 0.f, 10.f); break;
					case RP_INICIO: e.inicio = std::clamp(a.num, 0.f, 10.f); break;
					case RP_SOLO_DIBUJO: e.soloDibujo = a.num != 0.f; break;
				}
			}
		}
		if (phase == 0 && e.soloDibujo) { e.hbAncho = e.hbAlto = 1.f; e.hbX = e.hbY = 0.f; e.gracia = 0.f; }
		c.v = e;
		c.ver = g_version;
		return c.v;
	}

	void save() {
		std::error_code ec;
		std::filesystem::create_directories(fpp::saveDir(), ec);
		std::ofstream f(settingsFile());
		f << writeAll(g_base, g_rules);
	}

	void changed() {
		sanitize(g_base);
		g_version++;
		save();
		fpRefreshVisuals();
	}

	void touch() {
		g_version++;
		fpRefreshVisuals();
	}

	void load() {
		g_base = Tun{};
		g_rules = factoryRules();
		std::ifstream f(settingsFile());
		if (f) {
			std::stringstream ss; ss << f.rdbuf();
			Tun t; std::vector<Rule> rs; bool had = false;
			readAll(ss.str(), t, rs, had);
			sanitize(t);
			g_base = t;
			if (had) g_rules = rs;
		}
		g_version++;
	}

	void resetFactory() {
		g_base = Tun{};
		g_rules = factoryRules();
		changed();
	}

	std::vector<std::string> profiles() {
		std::vector<std::string> v;
		std::error_code ec;
		for (auto& e : std::filesystem::directory_iterator(profileDir(), ec)) {
			if (e.path().extension() == ".txt") v.push_back(fpp::pathStr(e.path().stem()));
		}
		std::sort(v.begin(), v.end());
		return v;
	}
	bool saveProfile(std::string const& name) {
		if (name.empty()) return false;
		std::string safe;
		for (char ch : name) safe += (std::isalnum(static_cast<unsigned char>(ch)) || ch == ' ' || ch == '-' || ch == '_') ? ch : '_';
		std::error_code ec;
		std::filesystem::create_directories(profileDir(), ec);
		std::ofstream f(profileDir() / (safe + ".txt"));
		f << writeAll(g_base, g_rules);
		return static_cast<bool>(f);
	}
	bool loadProfile(std::string const& name) {
		std::ifstream f(profileDir() / (name + ".txt"));
		if (!f) return false;
		std::stringstream ss; ss << f.rdbuf();
		Tun t; std::vector<Rule> rs; bool had = false;
		readAll(ss.str(), t, rs, had);
		g_base = t;
		g_rules = had ? rs : factoryRules();
		changed();
		return true;
	}
	void deleteProfile(std::string const& name) {
		std::error_code ec;
		std::filesystem::remove(profileDir() / (name + ".txt"), ec);
	}

	// ---- textos de los bloques ----
	const char* varName(int var) {
		switch (var) {
			case RV_SIEMPRE: return "siempre";
			case RV_VEHICULO: return "vehiculo";
			case RV_TAMANO: return "tamano";
			case RV_MOMENTO: return "momento";
		}
		return "?";
	}
	int varCount(int var) {
		switch (var) {
			case RV_VEHICULO: return 8;
			case RV_TAMANO: return 2;
			case RV_MOMENTO: return 2;
		}
		return 0;
	}
	const char* varValue(int var, int val) {
		static const char* veh[8] = {"cubo", "nave", "ufo", "bola", "wave", "robot", "arana", "swing"};
		if (var == RV_VEHICULO) return veh[std::clamp(val, 0, 7)];
		if (var == RV_TAMANO) return val ? "mini" : "normal";
		if (var == RV_MOMENTO) return val ? "al dibujar" : "al medir";
		return "";
	}
	const char* varHelp(int var) {
		switch (var) {
			case RV_SIEMPRE: return "La regla se aplica en todo momento, con cualquier vehiculo.";
			case RV_VEHICULO: return "El vehiculo en el que va el jugador en ese click (cubo, nave, wave...).";
			case RV_TAMANO: return "Si el jugador es normal o mini (portal pequeno).";
			case RV_MOMENTO: return "\"Al medir\": cuando el mod calcula los frames de cada click. \"Al dibujar\": la trayectoria que ves en pantalla.";
		}
		return "";
	}
	const char* parName(int par) {
		switch (par) {
			case RP_RESCATE: return "rescate";
			case RP_RESCATE_FR: return "margen rescate";
			case RP_ISLAS: return "sumar islitas";
			case RP_HITMED: return "hitbox al medir";
			case RP_CAJA_ESC: return "caja dibujada";
			case RP_GROSOR: return "grosor linea";
			case RP_COL_MANT: return "color mantener";
			case RP_COL_SOLT: return "color soltar";
			case RP_CAJAS: return "cajas de choque";
			case RP_LARGO: return "largo camino";
			case RP_ALT: return "camino contrario";
			case RP_FP_UMBRAL: return "frame perfect hasta";
			case RP_SOLTAR: return "contar soltar";
			case RP_OCULTAR: return "ocultar si mas de";
			case RP_F_PINCHOS: return "fallo: pinchos";
			case RP_F_BLOQUES: return "fallo: bloques";
			case RP_F_LIMITE: return "fallo: suelo/techo";
			case RP_F_RAMPAS: return "fallo: rampas";
			case RP_AGUANTE: return "aguantar extra";
			case RP_HB_ANCHO: return "hitbox ancho";
			case RP_HB_ALTO: return "hitbox alto";
			case RP_HB_X: return "hitbox mover x";
			case RP_HB_Y: return "hitbox mover y";
			case RP_GRACIA: return "gracia al chocar";
			case RP_INICIO: return "inicio del dibujo";
			case RP_SOLO_DIBUJO: return "solo en el dibujo";
		}
		return "?";
	}
	const char* parHelp(int par) {
		switch (par) {
			case RP_RESCATE: return "Si el camino choca, pero dando tu siguiente click un poco antes se salva, ese choque no cuenta (CAMBIA LA MEDICION).";
			case RP_RESCATE_FR: return "Cuantos frames antes de tu siguiente click real se permite adelantarlo para salvarte (de fabrica: 10). CAMBIA LA MEDICION.";
			case RP_ISLAS: return "Si entre tramos que pasan hay un hueco de 1 frame que no pasa, se siguen sumando (de fabrica: si). CAMBIA LA MEDICION.";
			case RP_HITMED: return "Multiplica la hitbox con la que el camino de prueba choca. 1 = la del juego. Menos de 1 = mas chica. CAMBIA LA MEDICION.";
			case RP_CAJA_ESC: return "Tamano de la caja roja que se dibuja donde moririas. Solo el dibujo.";
			case RP_GROSOR: return "Grosor de la linea de la trayectoria. Solo el dibujo.";
			case RP_COL_MANT: return "Color del camino si mantienes o haces click. Solo el dibujo.";
			case RP_COL_SOLT: return "Color del camino si sueltas. Solo el dibujo.";
			case RP_CAJAS: return "Dibujar o no la caja roja y azul donde moririas. Solo el dibujo.";
			case RP_LARGO: return "Cuantos segundos de camino se dibujan. Solo el dibujo.";
			case RP_ALT: return "Desde donde choca, dibujar tambien el camino con el boton contrario. Solo el dibujo.";
			case RP_FP_UMBRAL: return "Un click con ventana de hasta estos frames cuenta como frame perfect (contador dorado). No cambia la medicion.";
			case RP_SOLTAR: return "Si es no, los soltar de este vehiculo no se cuentan ni se muestran. No cambia la medicion.";
			case RP_OCULTAR: return "Clicks con mas frames que esto no se cuentan ni se muestran (0 = mostrar todos). No cambia la medicion.";
			case RP_F_PINCHOS: return "Tocar pinchos, sierras y otros peligros cuenta como perder. CAMBIA LA MEDICION.";
			case RP_F_BLOQUES: return "Chocar de frente con un bloque cuenta como perder. CAMBIA LA MEDICION.";
			case RP_F_LIMITE: return "Tocar el suelo o techo del nivel (los limites, en nave/wave/ufo...) cuenta como perder. CAMBIA LA MEDICION.";
			case RP_F_RAMPAS: return "Chocar con una rampa cuenta como perder. CAMBIA LA MEDICION.";
			case RP_AGUANTE: return "Frames que el click tiene que seguir vivo DESPUES de tu siguiente click (0 = hasta tu siguiente click). CAMBIA LA MEDICION.";
			case RP_HB_ANCHO: return "Ancho de la caja con la que choca el camino (x1 = la del juego). La caja roja dibujada es esa. CAMBIA LA MEDICION.";
			case RP_HB_ALTO: return "Alto de la caja con la que choca el camino (x1 = la del juego). CAMBIA LA MEDICION.";
			case RP_HB_X: return "Mueve la caja de choque hacia delante (+) o atras (-). CAMBIA LA MEDICION.";
			case RP_HB_Y: return "Mueve la caja de choque hacia arriba (+) o abajo (-). CAMBIA LA MEDICION.";
			case RP_GRACIA: return "Frames seguidos tocando algo para contar como perder (0 = al primer toque). Para roces que Mega Hack deja pasar. CAMBIA LA MEDICION.";
			case RP_INICIO: return "El dibujo empieza con el click X frames mas tarde (para alinearlo con el de Mega Hack). Solo el dibujo.";
			case RP_SOLO_DIBUJO: return "Si es si, hitbox y gracia de este vehiculo solo cambian el dibujo, no la medicion.";
		}
		return "";
	}
	int parKind(int par) {
		switch (par) {
			case RP_RESCATE: case RP_ISLAS: case RP_CAJAS: case RP_ALT:
			case RP_SOLTAR: case RP_F_PINCHOS: case RP_F_BLOQUES: case RP_F_LIMITE: case RP_F_RAMPAS: case RP_SOLO_DIBUJO: return 0;
			case RP_COL_MANT: case RP_COL_SOLT: return 2;
		}
		return 1;
	}
	void parRange(int par, float& lo, float& hi, float& step) {
		lo = 0.f; hi = 1.f; step = 0.1f;
		switch (par) {
			case RP_RESCATE_FR: lo = 1.f; hi = 30.f; step = 1.f; break;
			case RP_HITMED: lo = 0.2f; hi = 2.f; step = 0.05f; break;
			case RP_CAJA_ESC: lo = 0.1f; hi = 3.f; step = 0.05f; break;
			case RP_GROSOR: lo = 0.1f; hi = 4.f; step = 0.05f; break;
			case RP_LARGO: lo = 0.1f; hi = 5.f; step = 0.05f; break;
			case RP_FP_UMBRAL: lo = 0.f; hi = 10.f; step = 0.1f; break;
			case RP_OCULTAR: lo = 0.f; hi = 30.f; step = 0.5f; break;
			case RP_AGUANTE: lo = 0.f; hi = 30.f; step = 1.f; break;
			case RP_HB_ANCHO: case RP_HB_ALTO: lo = 0.3f; hi = 2.f; step = 0.05f; break;
			case RP_HB_X: case RP_HB_Y: lo = -15.f; hi = 15.f; step = 0.5f; break;
			case RP_GRACIA: lo = 0.f; hi = 5.f; step = 0.1f; break;
			case RP_INICIO: lo = 0.f; hi = 5.f; step = 0.1f; break;
		}
	}
	std::string actValue(RAct const& a) {
		switch (parKind(a.par)) {
			case 0: return a.num != 0.f ? "si" : "no";
			case 2: return fmt::format("{},{},{}", a.col.r, a.col.g, a.col.b);
		}
		if (a.par == RP_RESCATE_FR) return fmt::format("{} frames", static_cast<int>(std::lround(a.num)));
		if (a.par == RP_HITMED || a.par == RP_CAJA_ESC) return fmt::format("x{:.2f}", a.num);
		if (a.par == RP_LARGO) return fmt::format("{:.2f} s", a.num);
		if (a.par == RP_FP_UMBRAL) return fmt::format("{:.1f} frames", a.num);
		if (a.par == RP_OCULTAR) return a.num <= 0.f ? std::string("nunca") : fmt::format("{:.1f} frames", a.num);
		if (a.par == RP_AGUANTE) return fmt::format("{} frames", static_cast<int>(std::lround(a.num)));
		if (a.par == RP_HB_ANCHO || a.par == RP_HB_ALTO) return fmt::format("x{:.2f}", a.num);
		if (a.par == RP_HB_X || a.par == RP_HB_Y) return fmt::format("{:+.1f}", a.num);
		if (a.par == RP_GRACIA || a.par == RP_INICIO) return fmt::format("{:.1f} frames", a.num);
		return fmt::format("{:.2f}", a.num);
	}
	std::string ruleSentence(Rule const& r) {
		std::string s;
		bool always = r.conds.empty();
		for (auto& c : r.conds) if (c.var == RV_SIEMPRE) always = true;
		if (always && r.conds.size() <= 1) s = "Siempre";
		else {
			s = "Si ";
			bool first = true;
			for (auto& c : r.conds) {
				if (c.var == RV_SIEMPRE) continue;
				if (!first) s += " y ";
				first = false;
				s += fmt::format("el {} {} {}", varName(c.var), c.neg ? "no es" : "es", varValue(c.var, c.val));
			}
		}
		s += ": ";
		bool first = true;
		for (auto& a : r.acts) {
			if (!first) s += ", ";
			first = false;
			s += fmt::format("{} = {}", parName(a.par), actValue(a));
		}
		if (r.acts.empty()) s += "(sin acciones)";
		return s;
	}

	const char* vehName(int mode) {
		static const char* veh[8] = {"cubo", "nave", "ufo", "bola", "wave", "robot", "arana", "swing"};
		return veh[std::clamp(mode, 0, 7)];
	}
	float effNum(TunEff const& e, int par) {
		switch (par) {
			case RP_RESCATE: return e.rescate ? 1.f : 0.f;
			case RP_RESCATE_FR: return static_cast<float>(e.rescateFr);
			case RP_ISLAS: return e.islas ? 1.f : 0.f;
			case RP_HITMED: return e.hitMed;
			case RP_CAJA_ESC: return e.cajaEscala;
			case RP_GROSOR: return e.trajGrosor;
			case RP_CAJAS: return e.trajCajas ? 1.f : 0.f;
			case RP_LARGO: return e.trajSeg;
			case RP_ALT: return e.trajAlt ? 1.f : 0.f;
			case RP_FP_UMBRAL: return e.fpUmbral;
			case RP_SOLTAR: return e.contarSoltar ? 1.f : 0.f;
			case RP_OCULTAR: return e.ocultarMas;
			case RP_F_PINCHOS: return e.falloPinchos ? 1.f : 0.f;
			case RP_F_BLOQUES: return e.falloBloques ? 1.f : 0.f;
			case RP_F_LIMITE: return e.falloLimite ? 1.f : 0.f;
			case RP_F_RAMPAS: return e.falloRampas ? 1.f : 0.f;
			case RP_AGUANTE: return static_cast<float>(e.aguante);
			case RP_HB_ANCHO: return e.hbAncho;
			case RP_HB_ALTO: return e.hbAlto;
			case RP_HB_X: return e.hbX;
			case RP_HB_Y: return e.hbY;
			case RP_GRACIA: return e.gracia;
			case RP_INICIO: return e.inicio;
			case RP_SOLO_DIBUJO: return e.soloDibujo ? 1.f : 0.f;
		}
		return 0.f;
	}
	static std::string fpTitle(int mode, int size) {
		return fmt::format("FP: {}{}", vehName(mode), size == 1 ? " mini" : size == 0 ? " normal" : "");
	}
	Rule* fpRule(int mode, int size, bool create) {
		const std::string t = fpTitle(mode, size);
		for (auto& r : g_rules) if (!r.fabrica && r.titulo == t) return &r;
		if (!create) return nullptr;
		Rule r;
		r.titulo = t;
		r.conds.push_back({RV_VEHICULO, false, mode});
		if (size >= 0) r.conds.push_back({RV_TAMANO, false, size});
		g_rules.push_back(r);
		return &g_rules.back();
	}
	void fpSet(int mode, int size, int par, float num) {
		Rule* r = fpRule(mode, size, true);
		bool found = false;
		for (auto& a : r->acts) if (a.par == par) { a.num = num; found = true; }
		if (!found) r->acts.push_back({par, num});
		r->on = true;
		changed();
	}
	void fpClear(int mode, int size) {
		const std::string t = fpTitle(mode, size);
		g_rules.erase(std::remove_if(g_rules.begin(), g_rules.end(), [&](Rule const& r) { return !r.fabrica && r.titulo == t; }), g_rules.end());
		changed();
	}
	bool fpGet(int mode, int size, int par, float& out) {
		Rule* r = fpRule(mode, size, false);
		if (!r) return false;
		for (auto& a : r->acts) if (a.par == par) { out = a.num; return true; }
		return false;
	}
	void fpUnset(int mode, int size, int par) {
		Rule* r = fpRule(mode, size, false);
		if (!r) return;
		r->acts.erase(std::remove_if(r->acts.begin(), r->acts.end(), [par](RAct const& a) { return a.par == par; }), r->acts.end());
		if (r->acts.empty()) { fpClear(mode, size); return; }
		changed();
	}
}
