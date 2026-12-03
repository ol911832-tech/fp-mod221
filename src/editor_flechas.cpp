// @seccion editor-flechas | Editor de niveles: flechas finas (v0.58.0)
// @explica En la pestana Edit del editor de niveles hay 16 flechas nuevas que mueven lo seleccionado 0.001, 0.010, 0.100
// @explica o 1.000 (arriba, abajo, izquierda, derecha). Usan el mismo mover del juego, asi que se pueden deshacer.
// @explica La posicion de los objetos es un float: pasado x 8192 el paso mas fino que existe es 0.001, pasado x 16384
// @explica 0.002 y pasado x 32768 0.004. Cada objeto recuerda la posicion pedida (con sus 3 decimales), asi diez pasos de
// @explica 0.001 suman 0.010 aunque alguno no se vea, y abajo sale donde queda de verdad.
// @explica v0.58.1: boton "unid. / frames": en frames las flechas de izquierda y derecha mueven 0.001, 0.010, 0.100 o 1.000
// @explica frames a la velocidad que lleva el jugador ahi (1 frame = 1/240 s: a 3x son 1.95 unidades). Arriba y abajo
// @explica siguen en unidades (en vertical no hay una cuenta fija: depende del angulo con el que pasa el jugador).
// @explica v0.58.3: el juego mira los choques 240 veces por segundo, asi que mover de lado un pincho o un bloque menos
// @explica que lo que avanza el jugador en un frame casi nunca cambia el decimal (cambia de golpe al cruzar uno de esos
// @explica puntos). Lo que lo cambia poco a poco es la altura. En frames, arriba y abajo usan el ultimo analisis de
// @explica este nivel (con CBF con decimales): el borde que decide ese objeto y lo rapido que subia o bajaba el jugador
// @explica en el paso donde chocaba, y mueven lo justo para que el CBF cambie 0.001, 0.010, 0.100 o 1.000. De lado, en
// @explica frames, ademas de moverlo te dice cuanto falta para que el decimal salte.
// @explica v0.58.4: en frames ya no se usa solo lo rapido que subia el jugador: se usan las hitbox de verdad del paso donde
// @explica chocaba (la del jugador ya girada) en dos pruebas de decimales, y se calcula donde queda el borde con el objeto
// @explica movido. Con el cubo girando, la cuenta de antes se pasaba (en una prueba, un 57%). Si de lado el borde si
// @explica cambia poco a poco (una esquina girada contra el objeto), las flechas de lado tambien mueven por el CBF.
// @explica v0.58.6: el juego choca con los pinchos con la hitbox del jugador SIN girar (en tu prueba, la girada quedaba a 4
// @explica unidades del pincho y la sin girar lo tocaba justo en el borde): ahora se elige la que toca en el borde medido.
// @explica El CBF del analisis se mide en trozos de 0.001 desde donde hiciste click, asi que puede salir 0.001 arriba o abajo.
// @explica v0.58.7: boton "auto": escribes el CBF que quieres (por ejemplo 2.000) y el objeto se coloca solo. Con macros de
// @explica hasta 80 inputs el analisis mide ademas cada borde exacto (10 pruebas mas por borde, sin cambiar el conteo): el
// @explica CBF exacto es borde de despues menos borde de antes, y si vale justo 2.0000 el analisis da 2.000 desde cualquier
// @explica punto de tu click. Si no hay bordes exactos, queda +-0.001.
// @explica v0.58.8: "auto" y las flechas de frames de arriba y abajo usan un modelo con los caminos: todas las pruebas de
// @explica decimales del click (el camino tick a tick) y los pinchos que habia cerca en el analisis. Se calculan los dos
// @explica bordes con TODOS los pinchos donde estan ahora en el editor: si moviste un pincho y luego otro, o si el borde
// @explica pasa a decidirlo otro pincho, la cuenta sale bien (antes solo se miraba el pincho seleccionado). Si el borde
// @explica se va a otro tick, se usa que un click un tick mas tarde es el mismo salto un tick mas tarde. El analisis
// @explica guarda para esto la hitbox sin girar del jugador al chocar y la foto de los pinchos (solo lectura): hace falta
// @explica analizar una vez con v0.58.8. Sin eso se usa la cuenta de v0.58.7.
// @explica v0.59.0: cualquier vehiculo y cualquier objeto que mata al tocarlo, con la forma con la que choca el juego:
// @explica pinchos y monstruos con su caja, sierras con su circulo (el juego mira si el centro cae dentro de la hitbox del
// @explica jugador o si una esquina de la hitbox queda dentro del radio) y pinchos girados con su caja girada contra la
// @explica del jugador (el analisis guarda tambien el giro del jugador en cada paso). La hitbox del jugador se elige con
// @explica el borde medido (la normal o la de 0.3 del wave). En nave, wave, robot o si el click es en el aire, si el
// @explica borde pasa a otro frame el resultado sale como aproximado (analiza otra vez y pulsa auto). Bloques, rampas,
// @explica orbes, pads y portales cambian el camino, asi que el auto no los mueve (avisa). La ventana del auto tiene el
// @explica estilo del mod: el CBF de ahora, que decide cada borde y una vista previa de cuanto se movera.
// @explica Al guardar el nivel el juego escribe la posicion con 6 cifras (x 26674.746 se guardaba 26674.7): si con eso
// @explica el objeto no vuelve al mismo sitio al abrir el nivel, se escribe con los decimales que hacen falta. Si ya
// @explica volvia igual (lo normal: posiciones enteras o de medio en medio), el texto del nivel no cambia.
#include <Geode/Geode.hpp>
#include "fppath.hpp" // v0.61.14
#include <Geode/modify/EditorUI.hpp>
#include <Geode/modify/GameObject.hpp>
#include "lang.hpp"
#include "fineedge.hpp"
#include "fpui.hpp"
#include <memory>
#include <algorithm>
#include <cmath>
#include <map>
#include <cstdlib>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

using namespace geode::prelude;

namespace {

constexpr int kFineTag = 0x46500; // lejos de las etiquetas del juego (1..31)
constexpr float kSteps[4] = {0.001f, 0.01f, 0.1f, 1.f};
const char* const kStepTxt[4] = {"0.001", "0.010", "0.100", "1.000"};
const char* const kSpr[4] = {"edit_upBtn_001.png", "edit_downBtn_001.png", "edit_leftBtn_001.png", "edit_rightBtn_001.png"};
const ccColor3B kStepCol[4] = {{255, 120, 220}, {255, 200, 90}, {120, 230, 255}, {255, 255, 255}};

bool s_on = false;              // moviendo con una flecha fina
int s_fineSel = -1;             // v0.61.20: paso fino elegido para la cruceta de 2.2091 (0..3); -1 = pasos normales del juego
CCPoint s_step = {0.f, 0.f};    // cuanto se pidio (en unidades)
bool s_frames = false;          // v0.58.1: izquierda y derecha en frames (si no, en unidades)
float s_stepFrames = 0.f;       // en frames: cuantos (con signo); 0 = la flecha va en unidades
double s_lastUpf = 0.0;         // unidades por frame del ultimo objeto movido
bool s_noRound = false;         // v0.58.3: en frames por el CBF (sin redondear a 0.001 unidades)
double s_dy = 0.0;              // cuanto (en unidades, con todos sus decimales)
double s_dx = 0.0;              // v0.58.4: y de lado
struct Intent { double x, y; };
std::unordered_map<GameObject*, Intent> s_intent; // donde quiso dejar cada objeto (con decimales de verdad)
int s_moved = 0;
GameObject* s_last = nullptr;
Intent s_lastWant = {0.0, 0.0};

double round3(double v) { return std::round(v * 1000.0) / 1000.0; }

std::string trimNum(std::string t) {
	if (t.find('.') == std::string::npos) return t;
	while (!t.empty() && t.back() == '0') t.pop_back();
	if (!t.empty() && t.back() == '.') t.pop_back();
	if (t.empty() || t == "-") t = "0";
	if (t == "-0") t = "0";
	return t;
}

double toD(std::string_view tok) {
	std::string s(tok);
	return std::strtod(s.c_str(), nullptr);
}

// El juego lee la x como (float)atof(x) y la y como (float)(atof(y) + 90.0). Devuelve el texto mas corto (de 3 a 9
// decimales) con el que el objeto vuelve exactamente a su sitio, o "" si el que escribio el juego ya vale.
std::string betterX(float v, std::string_view tok) {
	if (static_cast<float>(toD(tok)) == v) return {};
	for (int p = 3; p <= 9; p++) {
		std::string t = trimNum(fmt::format("{:.{}f}", static_cast<double>(v), p));
		if (static_cast<float>(toD(t)) == v) return t;
	}
	return {};
}
std::string betterY(float v, std::string_view tok) {
	if (static_cast<float>(toD(tok) + 90.0) == v) return {};
	const double base = static_cast<double>(v) - 90.0;
	for (int p = 3; p <= 9; p++) {
		std::string t = trimNum(fmt::format("{:.{}f}", base, p));
		if (static_cast<float>(toD(t) + 90.0) == v) return t;
	}
	return {};
}

// "1,ID,2,X,3,Y,...": si X o Y pierden decimales, devuelve el texto arreglado en `out`.
bool fixSave(GameObject* o, std::string_view s, std::string& out) {
	size_t c[6];
	size_t from = 0;
	for (int i = 0; i < 6; i++) {
		const size_t k = s.find(',', from);
		if (k == std::string_view::npos) {
			if (i == 5) { c[5] = s.size(); break; }
			return false;
		}
		c[i] = k;
		from = k + 1;
	}
	if (s.substr(0, c[0]) != "1") return false;
	if (s.substr(c[1] + 1, c[2] - c[1] - 1) != "2") return false;
	if (s.substr(c[3] + 1, c[4] - c[3] - 1) != "3") return false;
	const std::string_view tx = s.substr(c[2] + 1, c[3] - c[2] - 1);
	const std::string_view ty = s.substr(c[4] + 1, c[5] - c[4] - 1);
	if (tx.empty() || ty.empty()) return false;
	const CCPoint p = o->getPosition();
	if (!std::isfinite(p.x) || !std::isfinite(p.y)) return false;
	const std::string nx = betterX(p.x, tx);
	const std::string ny = betterY(p.y, ty);
	if (nx.empty() && ny.empty()) return false;
	out.clear();
	out.reserve(s.size() + 16);
	out.append(s.substr(0, c[2] + 1));
	out.append(nx.empty() ? std::string(tx) : nx);
	out.append(s.substr(c[3], c[4] - c[3] + 1)); // ",3,"
	out.append(ny.empty() ? std::string(ty) : ny);
	out.append(s.substr(c[5]));
	return true;
}

// Unidades que avanza el jugador en un frame (1/240 s) en esa x, con los portales de velocidad del editor. Se mide con
// el tiempo del propio editor y se ajusta a la velocidad del juego mas cercana (0.5x, 1x, 2x, 3x, 4x).
const double kSpeeds[5] = {251.16008, 311.5801, 387.42014, 468.00015, 576.00018};
const char* const kSpeedTxt[5] = {"0.5x", "1x", "2x", "3x", "4x"};
int snapSpeed(double v) {
	if (!std::isfinite(v) || v <= 0.0) return -1;
	for (int i = 0; i < 5; i++) if (std::fabs(v - kSpeeds[i]) <= kSpeeds[i] * 0.03) return i;
	return -1;
}
double unitsPerFrameAt(LevelEditorLayer* lel, CCPoint p, int* speedIdx) {
	if (speedIdx) *speedIdx = -1;
	double v = 0.0;
	if (lel) {
		constexpr float D = 15.f;
		const float t = lel->timeForPos(p, 0, 0, false, 0);
		const float x0 = std::max(0.f, p.x - D);
		const float t0 = lel->timeForPos(CCPoint(x0, p.y), 0, 0, false, 0);
		const float t1 = lel->timeForPos(CCPoint(p.x + D, p.y), 0, 0, false, 0);
		const double vl = (t - t0) > 1e-6f ? static_cast<double>(p.x - x0) / static_cast<double>(t - t0) : 0.0;
		const double vr = (t1 - t) > 1e-6f ? static_cast<double>(D) / static_cast<double>(t1 - t) : 0.0;
		int k = snapSpeed(vl);
		if (k < 0) k = snapSpeed(vr);
		if (k >= 0) {
			if (speedIdx) *speedIdx = k;
			v = kSpeeds[k];
		} else {
			// si el tiempo del editor no sirve: el ultimo portal de velocidad antes de esa x (o la del inicio del nivel)
			int idx = -1;
			if (lel->m_levelSettings) {
				switch (static_cast<int>(lel->m_levelSettings->m_startSpeed)) {
					case 1: idx = 0; break;
					case 2: idx = 2; break;
					case 3: idx = 3; break;
					case 4: idx = 4; break;
					default: idx = 1; break;
				}
			}
			float bestX = -1e9f;
			if (lel->m_drawGridLayer && lel->m_drawGridLayer->m_speedObjects) {
				for (auto obj : CCArrayExt<GameObject*>(lel->m_drawGridLayer->m_speedObjects)) {
					if (!obj) continue;
					int k2 = -1;
					switch (obj->m_objectID) {
						case 200: k2 = 0; break;
						case 201: k2 = 1; break;
						case 202: k2 = 2; break;
						case 203: k2 = 3; break;
						case 1334: k2 = 4; break;
						default: break;
					}
					const float ox = obj->getPositionX();
					if (k2 >= 0 && ox <= p.x && ox > bestX) { bestX = ox; idx = k2; }
				}
			}
			if (idx >= 0) {
				if (speedIdx) *speedIdx = idx;
				v = kSpeeds[idx];
			}
		}
	}
	if (!(v > 0.0)) { v = kSpeeds[1]; if (speedIdx) *speedIdx = 1; }
	return v / 240.0;
}

// v0.58.4: el borde con las hitbox. Separacion con signo entre la hitbox del jugador (4 esquinas, girada) y la del objeto
// (positiva = se tocan), con los mismos ejes que usa el juego (los del objeto y los del jugador).
double satDepth(const double* qx, const double* qy, const CCRect& r) {
	const double rx[4] = {r.getMinX(), r.getMaxX(), r.getMaxX(), r.getMinX()};
	const double ry[4] = {r.getMinY(), r.getMinY(), r.getMaxY(), r.getMaxY()};
	double best = 1e18;
	auto axis = [&](double ax, double ay) {
		const double len = std::hypot(ax, ay);
		if (len < 1e-9) return;
		ax /= len; ay /= len;
		double qmin = 1e18, qmax = -1e18, rmin = 1e18, rmax = -1e18;
		for (int k = 0; k < 4; k++) {
			const double pq = qx[k] * ax + qy[k] * ay, pr = rx[k] * ax + ry[k] * ay;
			qmin = std::min(qmin, pq); qmax = std::max(qmax, pq);
			rmin = std::min(rmin, pr); rmax = std::max(rmax, pr);
		}
		best = std::min(best, std::min(qmax, rmax) - std::max(qmin, rmin));
	};
	axis(1.0, 0.0);
	axis(0.0, 1.0);
	// los dos lados de la hitbox del jugador: desde la esquina 0, los dos vectores mas cortos (el otro es la diagonal)
	double vx[3], vy[3], vl[3];
	for (int k = 1; k < 4; k++) { vx[k - 1] = qx[k] - qx[0]; vy[k - 1] = qy[k] - qy[0]; vl[k - 1] = std::hypot(vx[k - 1], vy[k - 1]); }
	int diag = 0;
	for (int k = 1; k < 3; k++) if (vl[k] > vl[diag]) diag = k;
	for (int k = 0; k < 3; k++) if (k != diag) axis(vx[k], vy[k]);
	return best;
}
// la separacion en ese subtiming (la hitbox del jugador entre las dos pruebas, en linea recta) con el objeto movido
double edgeDepth(const FPFineEdge& e, double sub, double dx, double dy) {
	const double span = e.subB - e.subA;
	const double t = (sub - e.subA) / span;
	double qx[4], qy[4];
	for (int k = 0; k < 4; k++) {
		qx[k] = e.boxA[k].x + t * (static_cast<double>(e.boxB[k].x) - e.boxA[k].x);
		qy[k] = e.boxA[k].y + t * (static_cast<double>(e.boxB[k].y) - e.boxA[k].y);
	}
	const CCRect r(static_cast<float>(e.obj.origin.x + dx), static_cast<float>(e.obj.origin.y + dy), e.obj.size.width, e.obj.size.height);
	if (e.hb != 0) {
		// v0.58.6: la misma hitbox sin girar (el juego choca asi con los pinchos): centro y lados de la girada
		const double cx = (qx[0] + qx[1] + qx[2] + qx[3]) * 0.25, cy = (qy[0] + qy[1] + qy[2] + qy[3]) * 0.25;
		double vx[3], vy[3], vl[3];
		for (int k = 1; k < 4; k++) { vx[k - 1] = qx[k] - qx[0]; vy[k - 1] = qy[k] - qy[0]; vl[k - 1] = std::hypot(vx[k - 1], vy[k - 1]); }
		int diag = 0;
		for (int k = 1; k < 3; k++) if (vl[k] > vl[diag]) diag = k;
		int s1 = diag == 0 ? 1 : 0, s2 = diag == 2 ? 1 : 2;
		double w = vl[s1], h = vl[s2];
		if (std::fabs(vy[s1]) > std::fabs(vx[s1])) std::swap(w, h); // el lado mas horizontal es el ancho
		if (e.hb == 2) { w *= 0.3; h *= 0.3; }
		const double ax[4] = {cx - w * 0.5, cx + w * 0.5, cx + w * 0.5, cx - w * 0.5};
		const double ay[4] = {cy - h * 0.5, cy - h * 0.5, cy + h * 0.5, cy + h * 0.5};
		return satDepth(ax, ay, r);
	}
	return satDepth(qx, qy, r);
}
// subtiming del borde con el objeto movido (dx, dy) desde el analisis, buscando cerca de `nearSub`; NaN si no sale.
// v0.58.5: el borde es donde la separacion vale lo mismo que en el borde medido (`target`), asi un desfase fijo entre la
// hitbox guardada y la del choque no cambia la cuenta.
double edgeRoot(const FPFineEdge& e, double dx, double dy, double nearSub, double target) {
	const double failDir = e.subA > e.edgeSub ? 1.0 : -1.0; // hacia donde se muere
	const double h = 0.002;
	auto f = [&](double sb) { return edgeDepth(e, sb, dx, dy) - target; };
	double a = nearSub;
	const bool startFail = f(a) > 0.0;
	const double dir = startFail ? -failDir : failDir; // si ahi ya muere, el borde esta hacia el lado que pasa
	double b = a;
	bool found = false;
	for (int i = 0; i < 750; i++) {
		b = a + dir * h;
		if ((f(b) > 0.0) != startFail) { found = true; break; }
		a = b;
	}
	if (!found) return std::nan("");
	for (int i = 0; i < 50; i++) {
		const double m = (a + b) * 0.5;
		if ((f(m) > 0.0) == startFail) a = m; else b = m;
	}
	return (a + b) * 0.5;
}

// v0.58.7: prepara el modelo de cada borde: que hitbox choca, y desde donde (el borde exacto si el analisis lo midio).
// `base` = CBF exacto (borde de despues menos borde de antes) si estan los dos; si no, el CBF del analisis.
void fineModel(FPFineQuery& q, std::vector<double>& r0, std::vector<double>& tg, double& base, bool& exactAll) {
	r0.assign(q.edges.size(), std::nan(""));
	tg.assign(q.edges.size(), 0.0);
	exactAll = std::isfinite(q.loEx) && std::isfinite(q.hiEx);
	for (size_t i = 0; i < q.edges.size(); i++) {
		auto& e = q.edges[i];
		if (!std::isfinite(e.edgeEx)) exactAll = false;
		if (!e.model) continue;
		// v0.58.6: la hitbox que de verdad choca es la que justo toca en el borde medido (girada, sin girar, o sin girar
		// a 0.3 en wave). Con el cubo contra los pinchos es la sin girar (la girada quedaba a 4 unidades).
		int bestHb = -1;
		double bestAbs = 1e18;
		for (int hb = 0; hb < 3; hb++) {
			e.hb = hb;
			const double dEdge = edgeDepth(e, e.edgeSub, 0.0, 0.0);
			const double dA = edgeDepth(e, e.subA, 0.0, 0.0);
			if (!(dA > dEdge + 1e-7)) continue; // hacia el lado que muere tiene que tocar mas
			if (std::fabs(dEdge) < bestAbs) { bestAbs = std::fabs(dEdge); bestHb = hb; }
		}
		if (bestHb < 0 || bestAbs > 1.0) { e.model = false; e.hb = 0; continue; }
		e.hb = bestHb;
		// anclado al borde (v0.58.5): el exacto si esta (v0.58.7), si no el medido
		r0[i] = std::isfinite(e.edgeEx) ? e.edgeEx : e.edgeSub;
		tg[i] = edgeDepth(e, r0[i], 0.0, 0.0);
	}
	base = exactAll ? q.hiEx - q.loEx : q.cbf;
}
// cambio del CBF desde el analisis con el objeto movido (mx, my) desde donde estaba en el analisis
double fineF(const FPFineQuery& q, const std::vector<double>& r0, const std::vector<double>& tg, double mx, double my) {
	double tot = 0.0;
	for (size_t i = 0; i < q.edges.size(); i++) {
		const auto& e = q.edges[i];
		if (e.model) {
			const double r = edgeRoot(e, mx, my, r0[i], tg[i]);
			if (std::isnan(r)) return std::nan("");
			tot += (e.early ? -1.0 : 1.0) * (r - r0[i]);
		} else {
			const double v = std::fabs(e.vyF);
			if (v > 1e-4) tot += (e.above ? -1.0 : 1.0) * my / v;
		}
	}
	return tot;
}
// lo que mostraria el analisis con ese CBF exacto: cuenta trozos de 0.001 desde tu click, asi que sale el exacto redondeado
// hacia abajo o hacia arriba (segun donde caiga tu click). Justo en un numero redondo (2.0000) sale siempre ese numero.
std::string fineShown(double w) {
	const double x = w * 1000.0;
	const double r = std::round(x);
	if (std::fabs(x - r) < 0.02) return fmt::format("{:.3f}", r / 1000.0);
	const double f = std::floor(x);
	return fmt::format(fmt::runtime(TL("{:.3f} o {:.3f}", "{:.3f} or {:.3f}")), f / 1000.0, (f + 1.0) / 1000.0);
}

float stepAt(float v) {
	const float a = std::fabs(v);
	return std::nextafter(a, INFINITY) - a;
}

// ---------------------------------------------------------------------------------------------
// v0.58.8: modelo con los caminos. Con todas las pruebas de decimales del click (el camino del jugador tick a tick en
// cada subtiming) se sabe donde estaria el jugador en cada tick para cualquier subtiming (entre dos pruebas, con la
// curvatura de todas). Con eso y la hitbox del jugador, cada objeto que mata cerca del camino da los subtimings en los
// que lo toca; el borde de antes es el ultimo de esos por debajo de la ventana y el de despues el primero por encima. Se
// usan todos los objetos donde estan AHORA en el editor, asi da igual cual moviste o si el borde pasa a decidirlo otro.
// Se ajusta con el borde exacto medido (con los objetos del analisis el modelo tiene que dar ese mismo borde).
// v0.59.0: cualquier vehiculo y cualquier objeto que mata al tocarlo, con la forma con la que choca el juego
// (GJBaseGameLayer::checkCollisions): pinchos y monstruos con su caja; sierras con el circulo (el juego mira si el centro
// de la sierra cae dentro de la hitbox del jugador o si alguna esquina de la hitbox queda dentro del radio; con "Fix
// Radius Collision", circulo contra circulo); pinchos girados (no de 90 en 90) con su caja girada contra la caja girada
// del jugador. La hitbox del jugador se elige con el borde medido (la normal, o la de 0.3 del wave).
constexpr double kInf = 1e300;
constexpr double kDeg = 3.14159265358979323846 / 180.0;
bool isHaz(GameObject* o) {
	return o && (o->m_objectType == GameObjectType::Hazard || o->m_objectType == GameObjectType::AnimatedHazard);
}
// que es lo seleccionado si no mata al tocarlo (para el aviso)
const char* kindTxt(GameObject* o) {
	if (!o) return TL("nada", "nothing");
	switch (static_cast<int>(o->m_objectType)) {
		case 0: case 21: return TL("un bloque", "a block");
		case 25: return TL("una rampa", "a slope");
		case 7: return TL("decoracion (no choca)", "decoration (no collision)");
		case 8: case 9: case 10: return TL("un pad", "a pad");
		case 11: case 12: case 13: case 29: return TL("una orbe", "an orb");
		case 3: case 4: case 5: case 6: case 14: case 15: case 16: case 17: case 18: case 19: case 23: case 24: case 26: case 27: case 28:
			return TL("un portal", "a portal");
		default: return TL("un objeto que no mata al tocarlo", "an object that doesn't kill on touch");
	}
}
bool sameRect(const CCRect& a, const CCRect& b, double tolPos, double tolSize) {
	return std::fabs(a.getMidX() - b.getMidX()) <= tolPos && std::fabs(a.getMidY() - b.getMidY()) <= tolPos
		&& std::fabs(a.size.width - b.size.width) <= tolSize && std::fabs(a.size.height - b.size.height) <= tolSize;
}
// un objeto que mata, con su forma
struct PObj {
	CCRect r;                 // su caja (getObjectRect)
	int shape = 0;            // 0 caja, 1 sierra (circulo), 2 caja girada
	double cx = 0.0, cy = 0.0, rad = 0.0;
	double ox[4] = {0, 0, 0, 0}, oy[4] = {0, 0, 0, 0};
	GameObject* o = nullptr;  // en el editor
	bool sel = false;         // se mueve con lo seleccionado
	int id = 0;
	PObj shifted(double dx, double dy) const {
		PObj p = *this;
		p.r.origin.x = static_cast<float>(static_cast<double>(p.r.origin.x) + dx);
		p.r.origin.y = static_cast<float>(static_cast<double>(p.r.origin.y) + dy);
		p.cx += dx; p.cy += dy;
		for (int k = 0; k < 4; k++) { p.ox[k] += dx; p.oy[k] += dy; }
		return p;
	}
	void bounds(double& x0, double& x1, double& y0, double& y1) const {
		x0 = r.getMinX(); x1 = r.getMaxX(); y0 = r.getMinY(); y1 = r.getMaxY();
		if (shape == 1) { x0 = std::min(x0, cx - rad); x1 = std::max(x1, cx + rad); y0 = std::min(y0, cy - rad); y1 = std::max(y1, cy + rad); }
		if (shape == 2) for (int k = 0; k < 4; k++) { x0 = std::min(x0, ox[k]); x1 = std::max(x1, ox[k]); y0 = std::min(y0, oy[k]); y1 = std::max(y1, oy[k]); }
	}
};
const char* shapeTxt(int sh) { return sh == 1 ? TL("sierra", "saw") : sh == 2 ? TL("girado", "rotated") : TL("caja", "box"); }
PObj objOfHaz(const FPFineHaz& h) {
	PObj p;
	p.r = h.rect; p.id = h.id;
	if (h.radius > 0.f) { p.shape = 1; p.rad = h.radius; p.cx = h.center.x; p.cy = h.center.y; }
	else if (h.oriented) { p.shape = 2; for (int k = 0; k < 4; k++) { p.ox[k] = h.obb[k].x; p.oy[k] = h.obb[k].y; } }
	return p;
}
PObj objOfGame(GameObject* o) {
	PObj p;
	p.o = o; p.id = o->m_objectID;
	p.r = o->getObjectRect();
	const float rad = o->getObjectRadius();
	if (rad > 0.f) {
		p.shape = 1; p.rad = rad;
		const CCPoint c = o->getRealPosition();
		p.cx = c.x; p.cy = c.y;
	} else if (static_cast<int>(o->getRotation()) % 90 != 0) {
		// al jugar, el juego le pone la caja girada (GameObject::updateIsOriented, con esta misma regla); pedirla aqui
		// deja el objeto igual que al darle a jugar
		if (OBB2D* ob = o->getOrientedBox()) { p.shape = 2; for (int k = 0; k < 4; k++) { p.ox[k] = ob->m_corners[k].x; p.oy[k] = ob->m_corners[k].y; } }
	}
	return p;
}
// la hitbox del jugador: la caja sin girar (getObjectRect) y la girada (para los pinchos girados)
struct PBox {
	double hw = 15.0, hh = 15.0, offx = 0.0, offy = 0.0; // mitades y centro desde el punto del camino
	bool obb = false;
	double ow = 15.0, oh = 15.0, ooffx = 0.0, ooffy = 0.0, rsg = -1.0, rofs = 0.0;
};
// dos cajas (4 esquinas cada una) se tocan: ejes de las dos (como OBB2D::overlaps en las dos direcciones)
bool satQuad(const double* ax, const double* ay, const double* bx, const double* by) {
	for (int box = 0; box < 2; box++) {
		const double* px = box == 0 ? ax : bx;
		const double* py = box == 0 ? ay : by;
		for (int e = 0; e < 2; e++) {
			const double nx = px[e + 1] - px[e], ny = py[e + 1] - py[e];
			if (std::fabs(nx) + std::fabs(ny) < 1e-12) continue;
			double a0 = kInf, a1 = -kInf, b0 = kInf, b1 = -kInf;
			for (int k = 0; k < 4; k++) {
				const double pa = ax[k] * nx + ay[k] * ny, pb = bx[k] * nx + by[k] * ny;
				a0 = std::min(a0, pa); a1 = std::max(a1, pa);
				b0 = std::min(b0, pb); b1 = std::max(b1, pb);
			}
			if (a1 < b0 || b1 < a0) return false;
		}
	}
	return true;
}
// el jugador en (x, y) con giro rot (grados) toca el objeto, como lo mira el juego
bool hitAt(const PBox& b, const PObj& o, double x, double y, double rot, bool fixR) {
	const double pcx = x + b.offx, pcy = y + b.offy;
	const double minX = pcx - b.hw, maxX = pcx + b.hw, minY = pcy - b.hh, maxY = pcy + b.hh;
	if (o.shape == 1) {
		if (fixR) return std::hypot(o.cx - x, o.cy - y) <= b.hw + o.rad;
		if (o.cx >= minX && o.cx <= maxX && o.cy >= minY && o.cy <= maxY) return true;
		const double qx[4] = {maxX, maxX, minX, minX}, qy[4] = {maxY, minY, minY, maxY};
		for (int k = 0; k < 4; k++) if (o.rad > std::hypot(qx[k] - o.cx, qy[k] - o.cy)) return true;
		return false;
	}
	if (o.r.getMinX() > maxX || minX > o.r.getMaxX() || o.r.getMinY() > maxY || minY > o.r.getMaxY()) return false;
	if (o.shape == 0 || !b.obb) return true;
	const double th = b.rsg * rot * kDeg + b.rofs;
	const double c = std::cos(th), sn = std::sin(th);
	const double X0 = c * b.ow, X1 = sn * b.ow, Y0 = -sn * b.oh, Y1 = c * b.oh;
	const double qcx = x + b.ooffx, qcy = y + b.ooffy;
	const double px[4] = {qcx - X0 - Y0, qcx + X0 - Y0, qcx + X0 + Y0, qcx - X0 + Y0};
	const double py[4] = {qcy - X1 - Y1, qcy + X1 - Y1, qcy + X1 + Y1, qcy - X1 + Y1};
	return satQuad(px, py, o.ox, o.oy);
}
// u en [u0, u1] donde |a + b u + c u^2| < H (hasta 3 tramos); devuelve cuantos
int quadIn(double a, double b, double c, double H, double u0, double u1, double out[][2]) {
	double cuts[8];
	int nc = 0;
	cuts[nc++] = u0;
	auto roots = [&](double A0) { // c u^2 + b u + A0 = 0
		if (std::fabs(c) < 1e-13) {
			if (std::fabs(b) > 1e-15) { const double r = -A0 / b; if (r > u0 && r < u1) cuts[nc++] = r; }
			return;
		}
		const double D = b * b - 4.0 * c * A0;
		if (D < 0.0) return;
		const double sq = std::sqrt(D);
		const double q = -0.5 * (b + (b >= 0.0 ? sq : -sq));
		const double r1 = q / c;
		const double r2 = std::fabs(q) > 1e-300 ? A0 / q : r1;
		if (r1 > u0 && r1 < u1) cuts[nc++] = r1;
		if (r2 > u0 && r2 < u1) cuts[nc++] = r2;
	};
	roots(a - H);
	roots(a + H);
	cuts[nc++] = u1;
	std::sort(cuts, cuts + nc);
	int n = 0;
	for (int i = 0; i + 1 < nc; i++) {
		if (!(cuts[i + 1] > cuts[i])) continue;
		const double mm = 0.5 * (cuts[i] + cuts[i + 1]);
		if (std::fabs(a + b * mm + c * mm * mm) < H) {
			if (n > 0 && out[n - 1][1] >= cuts[i]) out[n - 1][1] = cuts[i + 1];
			else if (n < 4) { out[n][0] = cuts[i]; out[n][1] = cuts[i + 1]; n++; }
		}
	}
	return n;
}
// un punto de un tick: subtiming, posicion y giro del jugador
struct PCol { double s, x, y, r; };
// curvatura (termino en s^2) de x, y y el giro de un tick segun el subtiming, por minimos cuadrados con todas las
// pruebas (las lejanas la fijan; las muy juntas del borde casi no cuentan). 0 si estan demasiado juntas.
void tickCurv(const std::vector<PCol>& col, double& cx, double& cy, double& cr) {
	cx = cy = cr = 0.0;
	if (col.size() < 3) return;
	const double s0 = col.front().s, s1 = col.back().s;
	if (s1 - s0 < 0.15) return;
	const double sc = 0.5 * (s0 + s1);
	double S[5] = {0, 0, 0, 0, 0}, X[3] = {0, 0, 0}, Y[3] = {0, 0, 0}, Q[3] = {0, 0, 0};
	for (const auto& c : col) {
		const double u = c.s - sc;
		double up = 1.0;
		for (int k = 0; k < 5; k++) { S[k] += up; up *= u; }
		X[0] += c.x; X[1] += c.x * u; X[2] += c.x * u * u;
		Y[0] += c.y; Y[1] += c.y * u; Y[2] += c.y * u * u;
		Q[0] += c.r; Q[1] += c.r * u; Q[2] += c.r * u * u;
	}
	auto det3 = [](double a, double b, double c, double d, double e, double f, double g, double h, double i) {
		return a * (e * i - f * h) - b * (d * i - f * g) + c * (d * h - e * g);
	};
	const double D = det3(S[0], S[1], S[2], S[1], S[2], S[3], S[2], S[3], S[4]);
	if (std::fabs(D) < 1e-18) return;
	cx = det3(S[0], S[1], X[0], S[1], S[2], X[1], S[2], S[3], X[2]) / D;
	cy = det3(S[0], S[1], Y[0], S[1], S[2], Y[1], S[2], S[3], Y[2]) / D;
	cr = det3(S[0], S[1], Q[0], S[1], S[2], Q[1], S[2], S[3], Q[2]) / D;
	if (!std::isfinite(cx) || std::fabs(cx) > 5.0) cx = 0.0;
	if (!std::isfinite(cy) || std::fabs(cy) > 5.0) cy = 0.0;
	if (!std::isfinite(cr) || std::fabs(cr) > 200.0) cr = 0.0;
}
struct PSide {
	bool ok = false;
	bool early = false;
	std::vector<const FPFineProbe*> pr; // ordenadas por subtiming (mismo comienzo)
	size_t maxJ = 0;
	PBox box;
	PBox baseBox;                 // la del analisis antes de elegir el tamano
	bool hasRot = false;          // las pruebas guardaron el giro del jugador
	double fixed = std::nan("");  // limite que no es de un objeto que mata (bloque, suelo, el bot): no se mueve
	double dLo = 0.0, dHi = 0.0;  // hasta donde se fia el modelo
	bool shift = false;           // fuera del tick de las pruebas: el mismo camino un tick antes o despues
	double meas = 0.0;            // borde medido (exacto si hay)
	bool exact = false;
	double off = 0.0;             // ajuste: medido menos modelo con los objetos del analisis
	double an = std::nan("");     // borde del modelo con los objetos del analisis
	double S0 = 0.0;              // principio del tick de las pruebas (subtiming entero)
	const std::vector<CCPoint>* xref = nullptr; // el camino mas largo que pasa (la x de cada tick)
	std::string why;
};
struct PEdge { double v = std::nan(""); int rect = -2; int tick = -1; bool sat = false; bool approx = false; };
// el borde dentro de [u0, u1] con una prueba que solo dice si choca: el mayor u que choca (lado de antes) o el menor
template <class F>
bool numEdge(const F& hit, double u0, double u1, bool early, double& out) {
	const int n = std::clamp(static_cast<int>(std::ceil((u1 - u0) / 0.004)), 8, 600);
	const double h = (u1 - u0) / n;
	if (early) {
		if (hit(u1)) { out = u1; return true; }
		double prevU = u1;
		for (int i = n - 1; i >= 0; i--) {
			const double u = u0 + h * i;
			if (hit(u)) {
				double a = u, b = prevU; // a choca, b no
				for (int k = 0; k < 44; k++) { const double mm = 0.5 * (a + b); if (hit(mm)) a = mm; else b = mm; }
				out = 0.5 * (a + b);
				return true;
			}
			prevU = u;
		}
		return false;
	}
	if (hit(u0)) { out = u0; return true; }
	double prevU = u0;
	for (int i = 1; i <= n; i++) {
		const double u = u0 + h * i;
		if (hit(u)) {
			double a = prevU, b = u; // a no choca, b si
			for (int k = 0; k < 44; k++) { const double mm = 0.5 * (a + b); if (hit(mm)) b = mm; else a = mm; }
			out = 0.5 * (a + b);
			return true;
		}
		prevU = u;
	}
	return false;
}
// Fuera del tick de las pruebas (el borde se movio a otro tick), si el jugador iba por el suelo antes del click en un
// vehiculo donde soltar no cambia nada: un click un tick mas tarde es el mismo camino un tick mas tarde, asi que en el
// tick j con el click en s + m esta donde estaba en el tick j - m con el click en s (la x de cada tick no depende del
// click). Si no, se alarga lo medido como mucho un tercio de tick y el resultado queda como aproximado.
PEdge sideEdge(const PSide& sd, const std::vector<PObj>& R, bool fixR) {
	PEdge out;
	double best = sd.early ? -kInf : kInf;
	std::vector<PCol> col;
	col.reserve(sd.pr.size());
	double ix[5][2], iy[5][2];
	std::vector<size_t> cand;
	std::vector<double> bx0(R.size()), bx1(R.size()), by0(R.size()), by1(R.size());
	for (size_t k = 0; k < R.size(); k++) R[k].bounds(bx0[k], bx1[k], by0[k], by1[k]);
	const std::vector<CCPoint>* xr = sd.xref;
	const int mLo = sd.shift ? -3 : 0, mHi = sd.shift ? 3 : 0;
	for (int m = mLo; m <= mHi; m++) {
		const double cLo = sd.shift ? std::max(sd.dLo, sd.S0 + m) : sd.dLo;
		const double cHi = sd.shift ? std::min(sd.dHi, sd.S0 + m + 1.0) : sd.dHi;
		if (!(cLo < cHi)) continue;
		if (m != 0 && !xr) continue;
		const size_t jEnd = m == 0 ? sd.maxJ : std::min(xr->size(), sd.maxJ + static_cast<size_t>(std::max(0, m)));
		for (size_t j = 1; j < jEnd; j++) {
			col.clear();
			const long jj = static_cast<long>(j) - m; // tick de las pruebas con la misma altura
			for (auto* p : sd.pr) {
				const bool hr = sd.hasRot && p->rot.size() == p->pts.size();
				if (m == 0) {
					if (p->pts.size() > j) col.push_back({p->sub, p->pts[j].x, p->pts[j].y, hr ? p->rot[j] : 0.0});
					continue;
				}
				if (jj >= static_cast<long>(p->pts.size())) continue;
				const size_t q = jj >= 0 ? static_cast<size_t>(jj) : 0; // antes del click: como al empezar
				col.push_back({p->sub + m, (*xr)[j].x, p->pts[q].y, hr ? p->rot[q] : 0.0});
			}
			if (col.size() < 2) continue;
			// el giro sin saltos de 360
			for (size_t i = 1; i < col.size(); i++) col[i].r += 360.0 * std::round((col[0].r - col[i].r) / 360.0);
			double xmin = col[0].x, xmax = xmin, ymin = col[0].y, ymax = ymin;
			for (auto& c : col) { xmin = std::min(xmin, c.x); xmax = std::max(xmax, c.x); ymin = std::min(ymin, c.y); ymax = std::max(ymax, c.y); }
			const double ext = std::max({sd.box.hw, sd.box.hh, sd.box.obb ? std::hypot(sd.box.ow, sd.box.oh) : 0.0});
			const double mx = ext + std::fabs(sd.box.offx) + 6.0, my = ext + std::fabs(sd.box.offy) + 12.0; // margen por lo que se alarga
			cand.clear();
			for (size_t k = 0; k < R.size(); k++) {
				if (bx1[k] < xmin - mx || bx0[k] > xmax + mx || by1[k] < ymin - my || by0[k] > ymax + my) continue;
				cand.push_back(k);
			}
			if (cand.empty()) continue;
			double cx = 0.0, cy = 0.0, cr = 0.0;
			tickCurv(col, cx, cy, cr);
			for (size_t i = 0; i + 1 < col.size(); i++) {
				const double sa = col[i].s, sb = col[i + 1].s;
				if (sb - sa < 1e-9) continue;
				double lo = i == 0 ? cLo : sa, hi = i + 2 == col.size() ? cHi : sb;
				lo = std::max(lo, cLo);
				hi = std::min(hi, cHi);
				if (!(lo < hi)) continue;
				// posicion = la de la prueba + recta entre las dos (sin la curvatura) + la curvatura: a + b u + c u^2, u = s - sa
				const double h = sb - sa;
				const double kx = ((col[i + 1].x - cx * sb * sb) - (col[i].x - cx * sa * sa)) / h;
				const double ky = ((col[i + 1].y - cy * sb * sb) - (col[i].y - cy * sa * sa)) / h;
				const double kr = ((col[i + 1].r - cr * sb * sb) - (col[i].r - cr * sa * sa)) / h;
				const double bxq = kx + 2.0 * cx * sa, byq = ky + 2.0 * cy * sa, brq = kr + 2.0 * cr * sa;
				const double x0 = col[i].x, y0 = col[i].y, r0 = col[i].r;
				for (size_t k : cand) {
					const PObj& o = R[k];
					double e = 0.0;
					bool got = false;
					if (o.shape == 0) {
						const CCRect& r = o.r;
						const int nx = quadIn(x0 + sd.box.offx - r.getMidX(), bxq, cx, sd.box.hw + r.size.width * 0.5, lo - sa, hi - sa, ix);
						if (nx == 0) continue;
						const int ny = quadIn(y0 + sd.box.offy - r.getMidY(), byq, cy, sd.box.hh + r.size.height * 0.5, lo - sa, hi - sa, iy);
						for (int p = 0; p < nx; p++)
							for (int q = 0; q < ny; q++) {
								const double u0 = std::max(ix[p][0], iy[q][0]), u1 = std::min(ix[p][1], iy[q][1]);
								if (!(u0 < u1)) continue;
								const double v = sd.early ? u1 : u0;
								if (!got || (sd.early ? v > e : v < e)) e = v;
								got = true;
							}
					} else {
						auto hit = [&](double u) {
							return hitAt(sd.box, o, x0 + bxq * u + cx * u * u, y0 + byq * u + cy * u * u, r0 + brq * u + cr * u * u, fixR);
						};
						got = numEdge(hit, lo - sa, hi - sa, sd.early, e);
					}
					if (!got) continue;
					const double v = sa + e;
					if (sd.early ? v > best : v < best) { best = v; out.rect = static_cast<int>(k); out.tick = static_cast<int>(j); }
				}
			}
		}
	}
	if (std::isfinite(sd.fixed)) {
		if (sd.early ? sd.fixed > best : sd.fixed < best) { best = sd.fixed; out.rect = -1; out.tick = -1; }
	}
	if (std::fabs(best) >= kInf * 0.5) return out; // nada lo mata en lo que se fia el modelo
	out.v = best;
	out.sat = sd.early ? best >= sd.dHi - 1e-9 : best <= sd.dLo + 1e-9; // muere hasta donde llega el modelo
	out.approx = !sd.shift && (best < sd.S0 - 1e-6 || best > sd.S0 + 1.0 + 1e-6);
	return out;
}
// lado de antes o de despues del click (las pruebas de ese lado de la ventana)
bool buildSide(const FPFinePaths& P, bool early, double mid, PSide& sd) {
	sd = PSide{};
	sd.early = early;
	const double cell = 1.0 / std::max(1, P.gridN);
	sd.exact = early ? std::isfinite(P.loEx) : std::isfinite(P.hiEx);
	sd.meas = early ? (sd.exact ? P.loEx : P.lo - 0.5 * cell) : (sd.exact ? P.hiEx : P.hi + 0.5 * cell);
	std::vector<const FPFineProbe*> v;
	for (const auto& p : P.probes) {
		if (p.pts.size() < 2) continue;
		if (early ? p.sub < mid : p.sub > mid) v.push_back(&p);
	}
	if (v.empty()) { sd.why = "sin pruebas"; return false; }
	// las del mismo comienzo (el tick donde empieza el camino y su primer punto)
	std::map<int, int> cnt;
	for (auto* p : v) cnt[p->t0]++;
	int t0 = v[0]->t0, bestN = 0;
	for (auto& [k, n] : cnt) if (n > bestN) { bestN = n; t0 = k; }
	std::vector<const FPFineProbe*> w;
	for (auto* p : v) if (p->t0 == t0) w.push_back(p);
	std::sort(w.begin(), w.end(), [](const FPFineProbe* a, const FPFineProbe* b) { return a->sub < b->sub; });
	for (auto* p : w) {
		if (!sd.pr.empty() && std::fabs(p->sub - sd.pr.back()->sub) < 1e-9) {
			if (p->pts.size() > sd.pr.back()->pts.size()) sd.pr.back() = p;
			continue;
		}
		if (!sd.pr.empty() && (std::fabs(p->pts[0].x - sd.pr[0]->pts[0].x) > 0.01f || std::fabs(p->pts[0].y - sd.pr[0]->pts[0].y) > 0.01f)) continue;
		sd.pr.push_back(p);
	}
	int nPass = 0, nFail = 0;
	sd.hasRot = true;
	for (auto* p : sd.pr) {
		if (p->ok == 1 && !p->bot) nPass++; else nFail++;
		sd.maxJ = std::max(sd.maxJ, p->pts.size());
		if (p->rot.size() != p->pts.size()) sd.hasRot = false;
	}
	if (nPass < 2 || nFail < 1) { sd.why = fmt::format("{} pruebas que pasan y {} que mueren", nPass, nFail); return false; }
	// la que muere mas cerca del borde: su hitbox y su centro
	const FPFineProbe* nearP = nullptr;
	for (auto* p : sd.pr) {
		if (p->ok == 1 && !p->bot) continue;
		if (early ? p->sub < sd.meas : p->sub > sd.meas) {
			if (!nearP || (early ? p->sub > nearP->sub : p->sub < nearP->sub)) nearP = p;
		}
	}
	if (!nearP) { sd.why = "sin prueba que muera junto al borde"; return false; }
	const FPFineProbe* box = nearP->hasPRect ? nearP : nullptr;
	if (!box) for (auto* p : sd.pr) if (p->hasPRect && (!box || std::fabs(p->sub - sd.meas) < std::fabs(box->sub - sd.meas))) box = p;
	if (!box) { sd.why = "sin la hitbox del jugador (analisis de antes de v0.58.8)"; return false; }
	PBox& b = sd.baseBox;
	b.hw = box->prect.size.width * 0.5;
	b.hh = box->prect.size.height * 0.5;
	b.offx = static_cast<double>(box->prect.getMidX()) - box->pts.back().x;
	b.offy = static_cast<double>(box->prect.getMidY()) - box->pts.back().y;
	// la caja girada: lados, centro y como va su angulo con el giro guardado (el mismo paso de la prueba)
	if (sd.hasRot && box->hasBox && !box->rot.empty()) {
		const double ex = box->box[1].x - box->box[0].x, ey = box->box[1].y - box->box[0].y;
		const double fx = box->box[3].x - box->box[0].x, fy = box->box[3].y - box->box[0].y;
		const double lw = std::hypot(ex, ey), lh = std::hypot(fx, fy);
		if (lw > 0.5 && lh > 0.5) {
			b.obb = true;
			b.ow = lw * 0.5; b.oh = lh * 0.5;
			const double ccx = (box->box[0].x + box->box[1].x + box->box[2].x + box->box[3].x) * 0.25;
			const double ccy = (box->box[0].y + box->box[1].y + box->box[2].y + box->box[3].y) * 0.25;
			b.ooffx = ccx - box->pts.back().x;
			b.ooffy = ccy - box->pts.back().y;
			const double th = std::atan2(ey, ex), rr = box->rot.back() * kDeg;
			auto wrap = [](double a) { while (a > 3.14159265358979) a -= 6.28318530717959; while (a < -3.14159265358979) a += 6.28318530717959; return a; };
			const double dNeg = wrap(th + rr), dPos = wrap(th - rr);
			if (std::fabs(dNeg) <= std::fabs(dPos)) { b.rsg = -1.0; b.rofs = dNeg; } else { b.rsg = 1.0; b.rofs = dPos; }
		}
	}
	sd.box = b;
	// lo que mata y no es un objeto que mata al tocarlo (bloque, suelo/techo) o lo decide el bot: ese limite se queda fijo
	auto hazKill = [](const FPFineProbe* p) { return p->ok == 0 && p->hasObj && (p->objType == 2 || p->objType == 47); };
	if (!hazKill(nearP)) sd.fixed = sd.meas;
	else {
		for (auto* p : sd.pr) {
			if (p->ok == 1 && !p->bot) continue;
			if (hazKill(p)) continue;
			if (early ? !(p->sub < sd.meas) : !(p->sub > sd.meas)) continue;
			if (!std::isfinite(sd.fixed) || (early ? p->sub > sd.fixed : p->sub < sd.fixed)) sd.fixed = p->sub;
		}
	}
	// el tick de las pruebas (todas en el mismo) y la x de cada tick
	sd.S0 = std::floor(sd.pr.front()->sub + 1e-9);
	for (auto* p : sd.pr) {
		if (std::floor(p->sub + 1e-9) != sd.S0) { sd.why = "pruebas en ticks distintos"; return false; }
		if (p->ok == 1 && !p->bot && (!sd.xref || p->pts.size() > sd.xref->size())) sd.xref = &p->pts;
	}
	sd.ok = true;
	return true;
}
void sideDomain(PSide& sd, double mid, bool shift) {
	sd.shift = shift;
	if (shift) {
		if (sd.early) { sd.dLo = sd.S0 - 2.0; sd.dHi = std::min(mid, sd.S0 + 3.0); }
		else { sd.dLo = std::max(mid, sd.S0 - 2.0); sd.dHi = sd.S0 + 3.0; }
	} else {
		if (sd.early) { sd.dLo = sd.S0 - 0.35; sd.dHi = std::min(mid, sd.S0 + 1.35); }
		else { sd.dLo = std::max(mid, sd.S0 - 0.35); sd.dHi = sd.S0 + 1.35; }
	}
}
struct PModel {
	bool ok = false;
	std::string why;
	FPFinePaths P;
	PSide sd[2];
	double mid = 0.0;
	bool exactAll = false;
	bool shift = false;
	double boxScale = 1.0;
	bool fixR = false;
	std::vector<PObj> an;          // objetos que matan del analisis
	std::vector<PObj> nonLethal;   // del analisis, que un camino que pasaba atravesaba (no matan: se ignoran)
	std::vector<PObj> cur;         // los del editor cerca del camino (sel = se mueven con el objeto)
	int nSel = 0, nSelHaz = 0;
	int nSaw = 0, nRot = 0;
	bool rotNoObb = false;         // hay pinchos girados pero sin la caja girada del jugador (aproximado)
	float zx0 = 0.f, zx1 = 0.f, zy0 = 0.f, zy1 = 0.f;
};
struct PW { double W = std::nan(""); PEdge e, l; bool approx = false; };
PW evalModel(const PModel& m, double dx, double dy) {
	std::vector<PObj> R;
	R.reserve(m.cur.size());
	for (const auto& c : m.cur) R.push_back(c.sel ? c.shifted(dx, dy) : c);
	PW w;
	w.e = sideEdge(m.sd[0], R, m.fixR);
	w.l = sideEdge(m.sd[1], R, m.fixR);
	if (!std::isfinite(w.e.v) || !std::isfinite(w.l.v) || w.e.sat || w.l.sat) return w;
	w.W = std::max(0.0, (w.l.v + m.sd[1].off) - (w.e.v + m.sd[0].off));
	w.approx = w.e.approx || w.l.approx || m.rotNoObb;
	return w;
}
bool buildModel(LevelEditorLayer* lel, GameObject* first, const std::vector<GameObject*>& sel, PModel& m) {
	m = PModel{};
	GJGameLevel* lvl = lel ? lel->m_level : nullptr;
	const int id = lvl ? lvl->m_levelID.value() : -1;
	const std::string name = lvl ? std::string(lvl->m_levelName) : std::string();
	m.P = fpFinePathsFor(id, name, first->getObjectRect());
	const auto& P = m.P;
	if (!P.levelOk) { m.why = TL("Analiza este nivel primero", "Analyze this level first"); return false; }
	if (!P.hasCbf) { m.why = TL("El ultimo analisis no tiene decimales (CBF con decimales y la pantallita del conteo)", "The last analysis has no decimals (CBF decimals and the count screen)"); return false; }
	if (P.click < 0) { m.why = TL("Este objeto no esta cerca del camino de ningun click medido", "This object isn't near the path of any measured click"); return false; }
	if (!isHaz(first)) { m.why = TL("modelo de caminos: solo con objetos que matan al tocarlos", "path model: only objects that kill on touch"); return false; }
	m.exactAll = std::isfinite(P.loEx) && std::isfinite(P.hiEx);
	m.fixR = lel && lel->m_levelSettings ? lel->m_levelSettings->m_fixRadiusCollision : P.fixRadius;
	const double cell = 1.0 / std::max(1, P.gridN);
	const double lo = std::isfinite(P.loEx) ? P.loEx : P.lo - 0.5 * cell;
	const double hi = std::isfinite(P.hiEx) ? P.hiEx : P.hi + 0.5 * cell;
	m.mid = (lo + hi) * 0.5;
	if (!buildSide(P, true, m.mid, m.sd[0])) { m.why = fmt::format("borde de antes: {}", m.sd[0].why); return false; }
	if (!buildSide(P, false, m.mid, m.sd[1])) { m.why = fmt::format("borde de despues: {}", m.sd[1].why); return false; }
	// fuera del tick medido: el mismo camino un tick antes o despues si ibas por el suelo (o techo) en un vehiculo donde
	// soltar no cambia el salto
	{
		const std::string& md = P.mode;
		const bool modeOk = md == "cubo" || md == "bola" || md == "arana" || md == "ufo" || md == "swing";
		const float ya = m.sd[0].pr[0]->pts[0].y, yb = m.sd[1].pr[0]->pts[0].y;
		m.shift = modeOk && std::fabs(ya - yb) < 0.01f;
	}
	for (int s = 0; s < 2; s++) sideDomain(m.sd[s], m.mid, m.shift);
	// zona de los caminos
	m.zx0 = 1e9f; m.zx1 = -1e9f; m.zy0 = 1e9f; m.zy1 = -1e9f;
	for (const auto& p : P.probes) for (const auto& q : p.pts) { m.zx0 = std::min(m.zx0, q.x); m.zx1 = std::max(m.zx1, q.x); m.zy0 = std::min(m.zy0, q.y); m.zy1 = std::max(m.zy1, q.y); }
	m.zx0 -= 60.f; m.zx1 += 60.f; m.zy0 -= 60.f; m.zy1 += 60.f;
	auto inZone = [&](const PObj& o) {
		double x0, x1, y0, y1;
		o.bounds(x0, x1, y0, y1);
		return !(x1 < m.zx0 || x0 > m.zx1 || y1 < m.zy0 || y0 > m.zy1);
	};
	// objetos del analisis (la foto) y los que mataron alguna prueba (por si la foto no los tiene)
	std::vector<PObj> all;
	if (P.hazOk) for (const auto& h : P.haz) { if (h.noTouch) continue; PObj o = objOfHaz(h); if (inZone(o)) all.push_back(o); }
	for (const auto& p : P.probes) {
		if (p.ok != 0 || !p.hasObj || !(p.objType == 2 || p.objType == 47)) continue;
		bool have = false;
		for (const auto& o : all) if (sameRect(o.r, p.obj, 0.01, 0.01)) { have = true; break; }
		if (!have) { PObj o; o.r = p.obj; all.push_back(o); }
	}
	// los que un camino que pasaba atravesaba: en el juego no matan (sin tocar, escondidos por un grupo, opciones del mod)
	auto crossed = [&](const PObj& o) {
		for (int s = 0; s < 2; s++) {
			const PSide& sd = m.sd[s];
			for (auto* p : sd.pr) {
				if (p->ok != 1 || p->bot) continue;
				const bool hr = p->rot.size() == p->pts.size();
				for (size_t j = 1; j < p->pts.size(); j++) {
					PBox b = sd.box;
					b.hw -= 0.01; b.hh -= 0.01; // lo que solo roza no cuenta
					if (hitAt(b, o, p->pts[j].x, p->pts[j].y, hr ? p->rot[j] : 0.0, m.fixR)) return true;
				}
			}
		}
		return false;
	};
	// el tamano de la hitbox del jugador: el que da los bordes medidos (la normal; en wave la de 0.3)
	const double scales[3] = {1.0, 1.0 / 0.3, 0.3};
	double bestErr = kInf;
	for (double sc : scales) {
		for (int s = 0; s < 2; s++) { PBox& b = m.sd[s].box; b = m.sd[s].baseBox; b.hw *= sc; b.hh *= sc; }
		std::vector<PObj> an, nl;
		for (const auto& o : all) (crossed(o) ? nl : an).push_back(o);
		double err = 0.0, offs[2] = {0.0, 0.0}, ans[2] = {0.0, 0.0};
		bool okc = true;
		for (int s = 0; s < 2; s++) {
			const PEdge e = sideEdge(m.sd[s], an, m.fixR);
			if (!std::isfinite(e.v) || e.sat) { okc = false; break; }
			ans[s] = e.v;
			offs[s] = m.sd[s].meas - e.v;
			err = std::max(err, std::fabs(offs[s]));
		}
		if (!okc) continue;
		if (err < bestErr - 1e-9) {
			bestErr = err;
			m.boxScale = sc;
			m.an = an; m.nonLethal = nl;
			for (int s = 0; s < 2; s++) { m.sd[s].off = offs[s]; m.sd[s].an = ans[s]; }
		}
		if (sc == 1.0 && err < 1e-4) break; // la normal ya cuadra
	}
	if (!(bestErr < 0.01)) {
		m.why = bestErr < kInf * 0.5 ? fmt::format("el modelo no cuadra con los bordes medidos ({:.4f} frames)", bestErr)
		                              : std::string("el modelo no encuentra los bordes con los objetos del analisis");
		return false;
	}
	for (int s = 0; s < 2; s++) { PBox& b = m.sd[s].box; b = m.sd[s].baseBox; b.hw *= m.boxScale; b.hh *= m.boxScale; }
	// los objetos del editor ahora
	if (lel && lel->m_objects) {
		for (auto o : CCArrayExt<GameObject*>(lel->m_objects)) {
			if (!isHaz(o) || o->m_isNoTouch) continue;
			// descarte rapido por la posicion (antes de pedir su forma)
			const CCPoint pp = o->getPosition();
			if (pp.x < m.zx0 - 200.f || pp.x > m.zx1 + 200.f || pp.y < m.zy0 - 200.f || pp.y > m.zy1 + 200.f) continue;
			PObj po = objOfGame(o);
			if (!inZone(po)) continue;
			po.sel = std::find(sel.begin(), sel.end(), o) != sel.end();
			if (!po.sel) {
				bool skip = false;
				for (const auto& nl : m.nonLethal) if (sameRect(nl.r, po.r, 0.75, 0.5)) { skip = true; break; }
				if (skip) continue;
			}
			if (po.shape == 1) m.nSaw++;
			if (po.shape == 2) m.nRot++;
			m.cur.push_back(po);
		}
	}
	for (auto so : sel) { if (!so) continue; m.nSel++; if (isHaz(so)) m.nSelHaz++; }
	bool firstIn = false;
	for (const auto& c : m.cur) if (c.o == first) { firstIn = true; break; }
	if (!firstIn) { m.why = TL("modelo de caminos: el objeto no esta en la zona del camino", "path model: the object isn't in the path area"); return false; }
	m.rotNoObb = m.nRot > 0 && !(m.sd[0].box.obb && m.sd[1].box.obb);
	m.ok = true;
	return true;
}
std::string rectTxt(const CCRect& r) { return fmt::format("({:.3f},{:.3f})", r.getMidX(), r.getMidY()); }
std::string bindTxt(const PModel& m, const PEdge& e) {
	if (e.rect == -1) return TL("fijo (no es un objeto que mata)", "fixed (not a killing object)");
	if (e.rect < 0 || e.rect >= static_cast<int>(m.cur.size())) return "?";
	const auto& c = m.cur[static_cast<size_t>(e.rect)];
	return fmt::format("{} {}{} tick {}", shapeTxt(c.shape), rectTxt(c.r), c.sel ? TL(" (este)", " (this one)") : "", e.tick);
}
// lo que cambio desde el analisis (objetos del editor que no estan donde estaban): para el log
std::string movedTxt(const PModel& m) {
	if (!m.P.hazOk) return "sin foto del analisis";
	std::string t;
	int n = 0;
	for (const auto& c : m.cur) {
		const PObj* best = nullptr;
		double bd = 1e9;
		for (const auto& r : m.an) {
			if (std::fabs(r.r.size.width - c.r.size.width) > 0.5f || std::fabs(r.r.size.height - c.r.size.height) > 0.5f) continue;
			const double d = std::hypot(r.r.getMidX() - c.r.getMidX(), r.r.getMidY() - c.r.getMidY());
			if (d < bd) { bd = d; best = &r; }
		}
		if (best && bd < 1e-4) continue;
		if (n++ < 6) t += fmt::format(" {}{}", rectTxt(c.r), best && bd < 5.0 ? fmt::format(" ({:+.5f},{:+.5f})", c.r.getMidX() - best->r.getMidX(), c.r.getMidY() - best->r.getMidY()) : std::string(" (nuevo)"));
	}
	if (n == 0) return "nada";
	if (n > 6) t += fmt::format(" y {} mas", n - 6);
	return t;
}

} // namespace

// v0.59.0: el movimiento en vertical para dejar el CBF en T (con el modelo de caminos); con el float de la posicion
// que lo deja mas cerca. No mueve nada.
struct PSolve { bool ok = false; double dy = 0.0, W = std::nan(""); bool approx = false; double wMin = 0.0, wMax = 0.0; PW w; };
PSolve solveModel(const PModel& m, double T, float y0) {
	PSolve r;
	auto Wd = [&](double dy) { return evalModel(m, 0.0, dy).W; };
	const PW w0 = evalModel(m, 0.0, 0.0);
	r.wMin = r.wMax = w0.W;
	if (!std::isfinite(w0.W)) return r;
	if (std::fabs(w0.W - T) < 5e-7) { r.ok = true; r.dy = 0.0; r.W = w0.W; r.w = w0; r.approx = w0.approx; return r; }
	// hacia arriba y hacia abajo: el movimiento mas corto que cruza el objetivo
	const double sg = w0.W > T ? 1.0 : -1.0;
	double bestD = std::nan(""), bestPrev = 0.0;
	for (int dir = -1; dir <= 1; dir += 2) {
		double prev = 0.0;
		for (int k = 0; k < 60; k++) {
			const double dd = dir * 0.0002 * std::pow(1.35, k);
			if (std::fabs(dd) > 8.0) break;
			const double w = Wd(dd);
			if (!std::isfinite(w)) break;
			r.wMin = std::min(r.wMin, w); r.wMax = std::max(r.wMax, w);
			if ((w - T) * sg <= 0.0) {
				if (!std::isfinite(bestD) || std::fabs(dd) < std::fabs(bestD)) { bestD = dd; bestPrev = prev; }
				break;
			}
			prev = dd;
		}
	}
	if (!std::isfinite(bestD)) return r;
	double a = bestPrev, b = bestD;
	for (int i = 0; i < 70; i++) {
		const double mm = (a + b) * 0.5;
		const double w = Wd(mm);
		if (std::isfinite(w) && (w - T) * sg > 0.0) a = mm; else b = mm;
	}
	double dy = (a + b) * 0.5;
	// la posicion es un float: de los floats de al lado, el que deja el CBF mas cerca del objetivo
	const float yt = static_cast<float>(static_cast<double>(y0) + dy);
	float bestY = yt, cand = yt;
	double bestErr = 1e18;
	for (int k = 0; k < 4; k++) cand = std::nextafter(cand, -INFINITY);
	for (int k = 0; k < 9; k++) {
		const double w = Wd(static_cast<double>(cand) - static_cast<double>(y0));
		if (std::isfinite(w) && std::fabs(w - T) < bestErr) { bestErr = std::fabs(w - T); bestY = cand; }
		cand = std::nextafter(cand, INFINITY);
	}
	dy = static_cast<double>(bestY) - static_cast<double>(y0);
	r.w = evalModel(m, 0.0, dy);
	r.W = r.w.W;
	r.approx = r.w.approx;
	r.dy = dy;
	r.ok = std::isfinite(r.W);
	return r;
}
const char* modeTxt(const std::string& md) {
	if (md == "cubo") return TL("cubo", "cube");
	if (md == "nave") return TL("nave", "ship");
	if (md == "ufo") return "ufo";
	if (md == "bola") return TL("bola", "ball");
	if (md == "wave") return "wave";
	if (md == "robot") return "robot";
	if (md == "arana") return TL("araña", "spider");
	if (md == "swing") return "swing";
	return md.c_str();
}
const char* objName(int shape) { return shape == 1 ? TL("Sierra", "Saw") : shape == 2 ? TL("Pincho girado", "Rotated spike") : TL("Pincho", "Spike"); }
// quien decide un borde (para la ventana)
std::string edgeWho(const PModel& m, const PEdge& e) {
	if (e.rect == -1) return TL("algo que no mata al tocarlo (bloque o suelo): no se mueve", "something that doesn't kill on touch (block or floor): it doesn't move");
	if (e.rect < 0 || e.rect >= static_cast<int>(m.cur.size())) return "?";
	const auto& c = m.cur[static_cast<size_t>(e.rect)];
	if (c.sel) return TL("este objeto", "this object");
	const char* nm = c.shape == 1 ? TL("otra sierra", "another saw") : c.shape == 2 ? TL("otro pincho girado", "another rotated spike") : TL("otro pincho", "another spike");
	return fmt::format(fmt::runtime(TL("{} (x {:.1f}, y {:.1f})", "{} (x {:.1f}, y {:.1f})")), nm, c.r.getMidX(), c.r.getMidY());
}

// v0.58.7: elegir el CBF al que se coloca el objeto (boton "auto")
// v0.59.0: con el estilo de las ventanas del mod, lo que decide cada borde y una vista previa de cuanto se movera
struct FPAutoInfo {
	double cur = 0.0;
	bool exact = false;
	bool model = false;
	std::string title;              // "Pincho · cubo · click 1"
	std::string edgeE, edgeL;       // quien decide cada borde
	bool approxNow = false;
};
struct FPAutoPreview { bool ok = false; double dy = 0.0, W = 0.0; bool approx = false; std::string why; };
class FPFineTargetPopup : public geode::Popup {
	static constexpr float W = 360.f, H = 262.f;
	TextInput* m_in = nullptr;
	double m_val = 0.0;
	bool m_exact = false;
	std::function<FPAutoPreview(double)> m_prev;
	std::function<void(double)> m_cb;
	CCNode* m_prevNode = nullptr;
	CCMenuItemSpriteExtra* m_ok = nullptr;
	void setVal(double v, bool toInput = true) {
		m_val = std::round(v * 10000.0) / 10000.0;
		if (toInput && m_in) {
			std::string t = fmt::format("{:.4f}", m_val);
			if (!t.empty() && t.back() == '0') t.pop_back(); // 2.000 o 2.0013
			m_in->setString(t);
		}
		this->updatePreview();
	}
	CCMenuItemSpriteExtra* btn(std::string const& txt, char const* tex, float minW, float pt, float h, std::function<void()> fn) {
		return CCMenuItemExt::createSpriteExtra(fpUiBtn(txt, tex, minW, pt, h), [fn](CCMenuItemSpriteExtra*) { if (fn) fn(); });
	}
	void label(CCNode* parent, std::string const& t, bool big, float pt, ccColor3B c, CCPoint pos, CCPoint anchor, float maxW) {
		auto l = fpUiText(t, big, pt, c);
		l->setAnchorPoint(anchor);
		l->setPosition(pos);
		if (maxW > 0.f) fpUiFit(l, maxW);
		parent->addChild(l);
	}
	void updatePreview() {
		if (!m_prevNode) return;
		m_prevNode->removeAllChildren();
		std::string t;
		ccColor3B col = {205, 215, 235};
		if (!m_prev) {
			t = TL("Sin vista previa (cuenta de antes de v0.58.8): se coloca al pulsar Colocar.", "No preview (pre-v0.58.8 calculation): it's placed when you press Place.");
		} else {
			const FPAutoPreview p = m_prev(m_val);
			if (!p.ok) { t = p.why; col = {255, 120, 120}; }
			else if (std::fabs(p.dy) < 1e-7) { t = TL("Ya está ahí: no hace falta moverlo.", "It's already there: no need to move it."); col = {120, 235, 150}; }
			else {
				t = fmt::format(fmt::runtime(TL("Se moverá {:.5f} unid. hacia {}  ->  CBF {:.4f}{}", "It will move {:.5f} units {}  ->  CBF {:.4f}{}")),
					std::fabs(p.dy), p.dy > 0 ? TL("arriba", "up") : TL("abajo", "down"), p.W,
					m_exact ? fmt::format(fmt::runtime(TL(" (al analizar sale {})", " (analysis shows {})")), fineShown(p.W)) : std::string(TL(" (+-0.001)", " (+-0.001)")));
				col = {120, 235, 150};
				if (p.approx) {
					t += TL(". Aproximado: el borde cambia de frame; analiza otra vez y pulsa auto para dejarlo justo.", ". Approximate: the edge moves to another frame; analyze again and press auto to make it exact.");
					col = {255, 214, 79};
				}
			}
		}
		auto para = fpUiParagraph(t, false, 10.5f, W - 48.f, col);
		para->setAnchorPoint({0.5f, 0.5f});
		para->ignoreAnchorPointForPosition(false);
		m_prevNode->addChild(para);
		if (m_ok) m_ok->setEnabled(true);
	}
	bool init(FPAutoInfo const& info, double def, std::function<FPAutoPreview(double)> prev, std::function<void(double)> cb) {
		m_prev = std::move(prev);
		m_cb = std::move(cb);
		m_exact = info.exact;
		if (!Popup::init(W, H, "GJ_square02.png")) return false;
		if (m_bgSprite) m_bgSprite->setOpacity(252);
		fpUiCloseBtn(m_closeBtn);
		auto root = m_mainLayer;
		// cabecera
		if (auto ic = CCSprite::createWithSpriteFrameName("GJ_starsIcon_001.png")) {
			ic->setScale(22.f / std::max(1.f, ic->getContentSize().width));
			ic->setPosition({46.f, H - 23.f});
			root->addChild(ic);
		}
		label(root, TL("Colocar en un CBF", "Place at a CBF"), true, 18.f, {255, 214, 79}, {64.f, H - 18.f}, {0.f, 0.5f}, W - 90.f);
		label(root, info.title, false, 10.f, {195, 210, 235}, {65.f, H - 34.f}, {0.f, 0.5f}, W - 90.f);
		auto line = CCLayerColor::create({0, 0, 0, 90}, W - 20.f, 2.f);
		line->setPosition({10.f, H - 47.f});
		root->addChild(line);
		// tarjeta "ahora"
		const float cw = W - 24.f;
		const float c1h = 64.f, c1y = H - 54.f - c1h;
		auto c1 = CCNode::create();
		c1->setPosition({12.f, c1y});
		c1->setContentSize({cw, c1h});
		root->addChild(c1);
		c1->addChild(fpUiCardBg(cw, c1h, 80, {0, 0, 0}));
		label(c1, TL("CBF AHORA", "CBF NOW"), true, 9.f, {170, 185, 210}, {10.f, c1h - 11.f}, {0.f, 0.5f}, 120.f);
		label(c1, info.exact ? fmt::format("{:.4f}", info.cur) : fmt::format("{:.3f}", info.cur), true, 22.f, {255, 255, 255}, {10.f, c1h - 33.f}, {0.f, 0.5f}, 120.f);
		label(c1, info.exact ? fmt::format(fmt::runtime(TL("al analizar sale {}", "analysis shows {}")), fineShown(info.cur))
		                     : std::string(TL("sin bordes exactos: +-0.001", "no exact edges: +-0.001")),
			false, 9.5f, {195, 210, 235}, {10.f, 10.f}, {0.f, 0.5f}, 125.f);
		const float rx = 142.f, rw = cw - rx - 8.f;
		if (info.model) {
			label(c1, TL("Borde de antes", "Before edge"), true, 9.5f, {255, 214, 79}, {rx, c1h - 11.f}, {0.f, 0.5f}, rw);
			label(c1, info.edgeE, false, 9.5f, {222, 230, 245}, {rx, c1h - 23.f}, {0.f, 0.5f}, rw);
			label(c1, TL("Borde de después", "After edge"), true, 9.5f, {255, 214, 79}, {rx, c1h - 39.f}, {0.f, 0.5f}, rw);
			label(c1, info.edgeL, false, 9.5f, {222, 230, 245}, {rx, c1h - 51.f}, {0.f, 0.5f}, rw);
		} else {
			auto para = fpUiParagraph(TL("Cuenta de antes de v0.58.8 (solo el objeto seleccionado). Analiza otra vez con esta versión para usar todos los objetos.",
				"Pre-v0.58.8 calculation (only the selected object). Analyze again with this version to use every object."), false, 9.5f, rw, {222, 230, 245});
			para->setAnchorPoint({0.f, 0.5f});
			para->ignoreAnchorPointForPosition(false);
			para->setPosition({rx, c1h / 2.f});
			c1->addChild(para);
		}
		// tarjeta "objetivo"
		const float c2h = 92.f, c2y = c1y - 8.f - c2h;
		auto c2 = CCNode::create();
		c2->setPosition({12.f, c2y});
		c2->setContentSize({cw, c2h});
		root->addChild(c2);
		c2->addChild(fpUiCardBg(cw, c2h, 80, {0, 0, 0}));
		label(c2, TL("CBF QUE QUIERES", "TARGET CBF"), true, 9.f, {170, 185, 210}, {10.f, c2h - 11.f}, {0.f, 0.5f}, 160.f);
		const float rowY = c2h - 36.f;
		m_in = TextInput::create(104.f, "2.000");
		m_in->setCommonFilter(CommonFilter::Float);
		m_in->setMaxCharCount(9);
		m_in->setCallback([this](std::string const& t) {
			char* end = nullptr;
			const double v = std::strtod(t.c_str(), &end);
			if (end != t.c_str() && std::isfinite(v)) { m_val = v; this->updatePreview(); }
		});
		m_in->setPosition({cw / 2.f, rowY});
		c2->addChild(m_in);
		auto menu = CCMenu::create();
		menu->setPosition({0.f, 0.f});
		c2->addChild(menu);
		const double adj[4] = {-0.01, -0.001, 0.001, 0.01};
		const char* adjT[4] = {"-0.01", "-0.001", "+0.001", "+0.01"};
		const float xs[4] = {cw / 2.f - 126.f, cw / 2.f - 80.f, cw / 2.f + 80.f, cw / 2.f + 126.f};
		for (int i = 0; i < 4; i++) {
			const double st = adj[i];
			auto b = btn(adjT[i], "GJ_button_04.png", 40.f, 10.f, 22.f, [this, st] { this->setVal(m_val + st); });
			b->setPosition({xs[i], rowY});
			menu->addChild(b);
		}
		m_prevNode = CCNode::create();
		m_prevNode->setPosition({cw / 2.f, 22.f});
		c2->addChild(m_prevNode);
		// botones
		auto bm = CCMenu::create();
		bm->setPosition({0.f, 0.f});
		root->addChild(bm);
		auto cancel = btn(TL("Cancelar", "Cancel"), "GJ_button_04.png", 92.f, 12.f, 26.f, [this] { this->onClose(nullptr); });
		cancel->setPosition({W / 2.f - 58.f, 24.f});
		bm->addChild(cancel);
		m_ok = btn(TL("Colocar", "Place"), "GJ_button_01.png", 92.f, 12.f, 26.f, [this] {
			auto cbk = m_cb;
			const double v = m_val;
			this->onClose(nullptr);
			if (cbk) cbk(v);
		});
		m_ok->setPosition({W / 2.f + 58.f, 24.f});
		bm->addChild(m_ok);
		setVal(def);
		return true;
	}
public:
	static void open(FPAutoInfo const& info, double def, std::function<FPAutoPreview(double)> prev, std::function<void(double)> cb) {
		auto p = new FPFineTargetPopup();
		if (p->init(info, def, std::move(prev), std::move(cb))) { p->autorelease(); p->show(); }
		else delete p;
	}
};

class $modify(FPFineEditorUI, EditorUI) {
	struct Fields {
		CCNode* info = nullptr; // v0.59.0: tarjeta con el aviso (estilo del mod)
		std::vector<CCLabelBMFont*> hLabels; // v0.58.1: los numeros de las flechas de izquierda y derecha
		std::vector<CCLabelBMFont*> vLabels; // v0.58.3: y los de arriba y abajo
		CCLabelBMFont* modeLabel = nullptr;
		// v0.61.20: panel del mod junto a la cruceta nueva
		std::vector<CCNode*> pStepBtns;
		std::vector<CCLabelBMFont*> pStepLbls;
		CCLabelBMFont* pModeLbl = nullptr;
		float pScale = 0.f;
	};

	void createMoveMenu() {
		EditorUI::createMoveMenu();
		s_intent.clear();
		s_frames = Mod::get()->getSavedValue<bool>("flechas-en-frames", false);
		m_fields->hLabels.clear();
		m_fields->vLabels.clear();
		m_fields->modeLabel = nullptr;
		// v0.61.20: GD 2.2091 trae la cruceta (createDpadMoveMenu); ahi no hay barra de botones donde meter los del mod
		if (m_dpadMoveNode && !m_legacyMoveMenu) { this->fpBuildDpadPanel(); return; }
		auto bar = m_editButtonBar;
		if (!bar || !bar->m_buttonArray) return;
		// v0.58.2: el juego llama loadFromItems(botones, columnas = "0049", filas = "0050")
		auto gm = GameManager::get();
		const int cols = std::max(1, gm->getIntGameVariable("0049"));
		const int rows = std::max(1, gm->getIntGameVariable("0050"));
		std::vector<CCMenuItemSpriteExtra*> ours; // en orden; nullptr = hueco
		// el boton que cambia izquierda y derecha entre unidades y frames (v0.58.1)
		{
			// v0.61.14: en GD 2.2091 getSpriteButton con sprite pide un argumento mas (offset + "idk"); se usa la forma con nombre de frame
			char const* icon = CCSprite::createWithSpriteFrameName("GJ_timeIcon_001.png") ? "GJ_timeIcon_001.png"
				: (CCSprite::createWithSpriteFrameName("edit_rightBtn_001.png") ? "edit_rightBtn_001.png" : nullptr);
			CCMenuItemSpriteExtra* btn = icon ? this->getSpriteButton(icon, menu_selector(FPFineEditorUI::onFpFineMode), nullptr, 0.9f) : nullptr;
			if (btn) {
				btn->setTag(kFineTag + 100);
				btn->setID("fine-move-mode");
				if (auto img = btn->getNormalImage()) {
					const CCSize sz = img->getContentSize();
					auto l = CCLabelBMFont::create("frames", "bigFont.fnt");
					if (l) {
						l->setPosition({sz.width / 2.f, std::max(5.f, sz.height * 0.16f)});
						img->addChild(l, 10);
						m_fields->modeLabel = l;
					}
				}
				ours.push_back(btn);
			}
		}
		// v0.58.7: "auto": coloca el objeto en el CBF que escribas
		{
			char const* icon = CCSprite::createWithSpriteFrameName("GJ_starsIcon_001.png") ? "GJ_starsIcon_001.png"
				: (CCSprite::createWithSpriteFrameName("edit_upBtn_001.png") ? "edit_upBtn_001.png" : nullptr);
			CCMenuItemSpriteExtra* btn = icon ? this->getSpriteButton(icon, menu_selector(FPFineEditorUI::onFpFineAuto), nullptr, 0.9f) : nullptr;
			if (btn) {
				btn->setTag(kFineTag + 101);
				btn->setID("fine-move-auto");
				if (auto img = btn->getNormalImage()) {
					const CCSize sz = img->getContentSize();
					if (auto l = CCLabelBMFont::create("auto", "bigFont.fnt")) {
						l->limitLabelWidth(std::max(10.f, sz.width * 0.8f), 0.34f, 0.05f);
						l->setColor({255, 230, 120});
						l->setPosition({sz.width / 2.f, std::max(5.f, sz.height * 0.16f)});
						img->addChild(l, 10);
					}
				}
				ours.push_back(btn);
			}
		}
		for (int s = 0; s < 4; s++) {
			for (int d = 0; d < 4; d++) {
				auto btn = this->getSpriteButton(kSpr[d], menu_selector(FPFineEditorUI::onFpFineMove), nullptr, 0.9f);
				if (!btn) continue;
				btn->setTag(kFineTag + s * 4 + d);
				btn->setID(fmt::format("fine-move-{}-{}", s, d));
				if (auto img = btn->getNormalImage()) {
					const CCSize sz = img->getContentSize();
					auto l = CCLabelBMFont::create(kStepTxt[s], "bigFont.fnt");
					if (l) {
						l->limitLabelWidth(std::max(10.f, sz.width * 0.8f), 0.34f, 0.05f);
						l->setColor(kStepCol[s]);
						l->setPosition({sz.width / 2.f, std::max(5.f, sz.height * 0.16f)});
						img->addChild(l, 10);
						if (d >= 2) m_fields->hLabels.push_back(l);
						else m_fields->vLabels.push_back(l);
					}
				}
				ours.push_back(btn);
			}
			// v0.58.2: si caben, cada paso en su fila (el primero junto al boton de unid./frames)
			if (cols >= 5) while (ours.size() % static_cast<size_t>(cols) != 0) ours.push_back(nullptr);
		}
		while (!ours.empty() && ours.back() == nullptr) ours.pop_back();
		if (ours.empty()) return;
		// huecos invisibles: lo nuestro empieza en una pagina nueva
		auto spacer = [&]() -> CCMenuItemSpriteExtra* {
			auto sp = this->getSpriteButton("edit_upBtn_001.png", menu_selector(FPFineEditorUI::onFpFineNop), nullptr, 0.9f);
			if (sp) { sp->setVisible(false); sp->setEnabled(false); sp->setTag(kFineTag + 200); }
			return sp;
		};
		const size_t perPage = static_cast<size_t>(cols) * static_cast<size_t>(rows);
		const size_t n0 = bar->m_buttonArray->count();
		if (perPage > 0 && n0 % perPage != 0) {
			for (size_t i = n0 % perPage; i < perPage; i++) if (auto sp = spacer()) bar->m_buttonArray->addObject(sp);
		}
		for (auto btn : ours) {
			if (btn) bar->m_buttonArray->addObject(btn);
			else if (auto sp = spacer()) bar->m_buttonArray->addObject(sp);
		}
		this->fpFineLabels();
		bar->reloadItems(cols, rows);
	}

	void createDpadMoveMenu(CCArray* buttons) {
		EditorUI::createDpadMoveMenu(buttons);
		this->fpBuildDpadPanel();
	}

	// v0.61.20: con un paso fino elegido, las flechas de la cruceta (y las teclas) mueven ese paso fino
	void moveObjectCall(EditCommand command) {
		if (!s_on && s_fineSel >= 0) {
			const CCPoint p = EditorUI::moveForCommand(command);
			if (p.x != 0.f || p.y != 0.f) {
				const int d = p.y > 0.f ? 0 : p.y < 0.f ? 1 : p.x < 0.f ? 2 : 3;
				auto tagNode = CCNode::create();
				tagNode->setTag(kFineTag + s_fineSel * 4 + d);
				this->onFpFineMove(tagNode);
				return;
			}
		}
		EditorUI::moveObjectCall(command);
	}

	void onFpPanelStep(CCObject* sender) {
		const int i = sender ? sender->getTag() - (kFineTag + 300) : -1;
		s_fineSel = (i < 0 || i > 3 || i == s_fineSel) ? -1 : i;
		this->fpPanelLabels();
		this->fpFineShow(s_fineSel < 0 ? std::string(TL("Cruceta: pasos normales del juego", "D-pad: normal game steps"))
		                                : std::string(TL("Cruceta en paso fino ", "D-pad on fine step ")) + kStepTxt[s_fineSel]);
	}

	void fpPanelLabels() {
		auto fit = [](CCLabelBMFont* l, float base) {
			if (!l) return;
			l->setScale(base);
			auto par = l->getParent();
			fpUiFit(l, (par ? par->getContentSize().width : 40.f) - 8.f);
		};
		const float base = m_fields->pScale > 0.f ? m_fields->pScale : 0.2f;
		for (size_t i = 0; i < m_fields->pStepLbls.size() && i < 4; i++) {
			auto l = m_fields->pStepLbls[i];
			if (!l) continue;
			l->setString(s_frames ? fmt::format("{}f", kStepTxt[i]).c_str() : kStepTxt[i]);
			fit(l, base);
			l->setColor(kStepCol[i]);
			if (i < m_fields->pStepBtns.size() && m_fields->pStepBtns[i]) {
				auto ch = m_fields->pStepBtns[i]->getChildren();
				if (ch && ch->count() > 0)
					if (auto bg = typeinfo_cast<CCNodeRGBA*>(ch->objectAtIndex(0)))
						bg->setColor(static_cast<int>(i) == s_fineSel ? ccColor3B{110, 255, 110} : ccColor3B{255, 255, 255});
			}
		}
		if (auto l = m_fields->pModeLbl) {
			l->setString(s_frames ? "frames" : TL("unid.", "units"));
			l->setColor(s_frames ? ccColor3B{120, 255, 120} : ccColor3B{255, 255, 255});
			fit(l, base);
		}
	}

	void fpBuildDpadPanel() {
		auto node = m_dpadMoveNode;
		if (!node) return;
		if (auto old = node->getChildByID("fp-fine-panel"_spr)) old->removeFromParent();
		m_fields->pStepBtns.clear();
		m_fields->pStepLbls.clear();
		m_fields->pModeLbl = nullptr;
		m_fields->pScale = 0.f;
		s_fineSel = -1;
		s_intent.clear();
		s_frames = Mod::get()->getSavedValue<bool>("flechas-en-frames", false);

		auto menu = CCMenu::create();
		menu->setID("fp-fine-panel"_spr);
		menu->setPosition({0.f, 0.f});
		node->addChild(menu, 50);

		constexpr float kH = 15.f, kStepW = 40.f, kGap = 2.f, kRow = 17.f;
		auto label = [](CCNode* n) -> CCLabelBMFont* {
			auto ch = n ? n->getChildren() : nullptr;
			return ch && ch->count() > 1 ? typeinfo_cast<CCLabelBMFont*>(ch->objectAtIndex(1)) : nullptr;
		};
		const char* tex = "GJ_button_04.png";
		// fila de arriba: los 4 pasos finos (se centran en x = 0..panelW, y = +kRow/2)
		const float panelW = 4.f * kStepW + 3.f * kGap;
		for (int i = 0; i < 4; i++) {
			auto spr = fpUiBtn(kStepTxt[i], tex, kStepW, 8.f, kH, kStepW);
			auto btn = CCMenuItemSpriteExtra::create(spr, this, menu_selector(FPFineEditorUI::onFpPanelStep));
			btn->setTag(kFineTag + 300 + i);
			btn->setID(fmt::format("fine-step-{}", i));
			btn->setPosition({kStepW / 2.f + i * (kStepW + kGap), kRow / 2.f});
			menu->addChild(btn);
			m_fields->pStepBtns.push_back(spr);
			auto l = label(spr);
			m_fields->pStepLbls.push_back(l);
			if (l && m_fields->pScale <= 0.f) m_fields->pScale = l->getScale();
		}
		// fila de abajo: unidades/frames y auto
		{
			auto spr = fpUiBtn(s_frames ? "frames" : TL("unid.", "units"), tex, 70.f, 8.f, kH, 80.f);
			auto btn = CCMenuItemSpriteExtra::create(spr, this, menu_selector(FPFineEditorUI::onFpFineMode));
			btn->setTag(kFineTag + 100);
			btn->setID("fine-move-mode");
			btn->setPosition({panelW * 0.25f, -kRow / 2.f});
			menu->addChild(btn);
			m_fields->pModeLbl = label(spr);
		}
		{
			auto spr = fpUiBtn("auto", tex, 70.f, 8.f, kH, 80.f);
			auto btn = CCMenuItemSpriteExtra::create(spr, this, menu_selector(FPFineEditorUI::onFpFineAuto));
			btn->setTag(kFineTag + 101);
			btn->setID("fine-move-auto");
			btn->setPosition({panelW * 0.75f, -kRow / 2.f});
			menu->addChild(btn);
			if (auto l = label(spr)) l->setColor({255, 230, 120});
		}
		this->fpPanelLabels();
		this->fpPlaceDpadPanel();
		Ref<FPFineEditorUI> self(this);
		Loader::get()->queueInMainThread([self] {
			if (self->m_dpadMoveNode) self->fpPlaceDpadPanel(); // otra vez cuando el juego ya acomodo la cruceta
		});
	}

	// encima de la cruceta, alineado a su izquierda (en el espacio de la cruceta, con lo que mida de verdad)
	void fpPlaceDpadPanel() {
		auto node = m_dpadMoveNode;
		if (!node) return;
		auto menu = node->getChildByID("fp-fine-panel"_spr);
		if (!menu) return;
		bool have = false;
		float minX = 0.f, minY = 0.f, maxX = 0.f, maxY = 0.f;
		if (m_dpadArrowButtons) {
			for (auto o : CCArrayExt<CCNode*>(m_dpadArrowButtons)) {
				auto p = o ? o->getParent() : nullptr;
				if (!p) continue;
				const CCRect r = o->boundingBox();
				const CCPoint a = node->convertToNodeSpace(p->convertToWorldSpace(r.origin));
				const CCPoint b = node->convertToNodeSpace(p->convertToWorldSpace(CCPoint(r.getMaxX(), r.getMaxY())));
				const float x0 = std::min(a.x, b.x), x1 = std::max(a.x, b.x), y0 = std::min(a.y, b.y), y1 = std::max(a.y, b.y);
				if (!have) { minX = x0; maxX = x1; minY = y0; maxY = y1; have = true; }
				else { minX = std::min(minX, x0); maxX = std::max(maxX, x1); minY = std::min(minY, y0); maxY = std::max(maxY, y1); }
			}
		}
		if (!have) {
			const CCSize cs = node->getContentSize();
			minX = 0.f; minY = 0.f; maxX = cs.width; maxY = cs.height;
		}
		menu->setPosition({minX, maxY + 6.f + 17.f}); // 17 = media altura de las dos filas + margen
	}

	void onFpFineNop(CCObject*) {}

	CCPoint moveForCommand(EditCommand command) {
		if (s_on) return s_step;
		return EditorUI::moveForCommand(command);
	}

	void moveObject(GameObject* object, CCPoint offset) {
		if (!s_on || !object) {
			EditorUI::moveObject(object, offset);
			return;
		}
		// v0.58.0: cada objeto va a su posicion pedida (con 3 decimales), al float mas cercano
		const CCPoint cur = object->getPosition();
		Intent in{static_cast<double>(cur.x), static_cast<double>(cur.y)};
		auto it = s_intent.find(object);
		if (it != s_intent.end() && static_cast<float>(it->second.x) == cur.x && static_cast<float>(it->second.y) == cur.y) in = it->second;
		if (s_stepFrames != 0.f) {
			// v0.58.1: en frames, a la velocidad que lleva el jugador en ese objeto (sin redondear a 0.001 unidades)
			const double upf = unitsPerFrameAt(m_editorLayer, cur, nullptr);
			s_lastUpf = upf;
			in.x = std::round((in.x + static_cast<double>(s_stepFrames) * upf) * 1e7) / 1e7;
		} else if (s_noRound) {
			// v0.58.3: en frames por el CBF: lo justo (sin redondear)
			if (s_dx != 0.0) in.x = std::round((in.x + s_dx) * 1e7) / 1e7;
			if (s_dy != 0.0) in.y = std::round((in.y + s_dy) * 1e7) / 1e7;
		} else {
			// solo el eje que se mueve (el otro se queda como estaba)
			if (s_step.x != 0.f) in.x = round3(in.x + static_cast<double>(s_step.x));
			if (s_step.y != 0.f) in.y = round3(in.y + static_cast<double>(s_step.y));
		}
		const CCPoint want(static_cast<float>(in.x), static_cast<float>(in.y));
		EditorUI::moveObject(object, CCPoint(want.x - cur.x, want.y - cur.y));
		const CCPoint got = object->getPosition();
		if (got.x != want.x || got.y != want.y) in = {static_cast<double>(got.x), static_cast<double>(got.y)}; // el juego lo limito
		s_intent[object] = in;
		s_moved++;
		s_last = object;
		s_lastWant = in;
	}

	void onFpFineMove(CCObject* sender) {
		const int t = sender ? sender->getTag() - kFineTag : -1;
		if (t < 0 || t >= 16) return;
		const float st = kSteps[t / 4];
		const int d = t % 4;
		s_step = d == 0 ? CCPoint(0.f, st) : d == 1 ? CCPoint(0.f, -st) : d == 2 ? CCPoint(-st, 0.f) : CCPoint(st, 0.f);
		s_stepFrames = 0.f;
		s_lastUpf = 0.0;
		s_noRound = false;
		s_dy = 0.0;
		std::string vInfo;
		if (s_frames) {
			// v0.58.4: en frames, con el ultimo analisis: se mueve lo justo para que el CBF cambie lo pedido, calculado con
			// las hitbox de verdad del paso donde chocaba (la del jugador ya girada). Si de lado no cambia el decimal, las
			// flechas de lado mueven lo que avanza el jugador (como antes).
			GameObject* first = this->fpFineFirst();
			if (!first) { this->fpFineShow(TL("Selecciona algo primero", "Select something first")); return; }
			const bool vert = d < 2;
			const double sgn = (d == 0 || d == 3) ? 1.0 : -1.0;
			// v0.58.8: arriba y abajo con el modelo de caminos (todos los pinchos donde estan ahora)
			if (vert && this->fpFineModelArrow(t, d)) return;
			double rate = 0.0;
			std::string why;
			FPFineQuery q;
			const bool have = this->fpFineQuery(first, q, rate, why) || !q.edges.empty();
			if (have) {
				const CCRect now = first->getObjectRect();
				const double d0x = static_cast<double>(now.getMidX()) - q.edges[0].oMidX;
				const double d0y = static_cast<double>(now.getMidY()) - q.edges[0].oMidY;
				std::vector<double> r0, tg;
				double base = q.cbf;
				bool exactAll = false;
				fineModel(q, r0, tg, base, exactAll);
				auto F = [&](double mx, double my) { return fineF(q, r0, tg, mx, my); };
				auto G = [&](double m) { return vert ? F(d0x, d0y + sgn * m) : F(d0x + sgn * m, d0y); };
				const double f0 = G(0.0);
				const double eps = 0.02;
				const double s1 = (G(eps) - f0) / eps;
				const bool useCbf = std::isfinite(f0) && std::isfinite(s1) && std::fabs(s1) > (vert ? 1e-4 : 0.01);
				if (useCbf) {
					// lo justo para que el CBF cambie `st` (por el modelo)
					double lo = 0.0, hi = static_cast<double>(st) / std::fabs(s1);
					double ghi = std::fabs(G(hi) - f0);
					int guard = 0;
					while (std::isfinite(ghi) && ghi < st && hi < 60.0 && guard++ < 40) { lo = hi; hi *= 1.5; ghi = std::fabs(G(hi) - f0); }
					double m = hi;
					if (std::isfinite(ghi) && ghi >= st) {
						for (int i = 0; i < 50; i++) {
							const double mm = (lo + hi) * 0.5;
							const double gm = std::fabs(G(mm) - f0);
							if (!std::isfinite(gm) || gm >= st) hi = mm; else lo = mm;
						}
						m = (lo + hi) * 0.5;
					} else {
						m = static_cast<double>(st) / std::fabs(s1); // fuera del modelo: lo de la pendiente
					}
					if (!(m > 0.0) || m > 60.0) { this->fpFineShow(TL("Ahi el objeto casi no cambia el CBF: no se puede ajustar asi", "There the object barely changes the CBF: it can't be tuned this way")); return; }
					s_noRound = true;
					s_dx = vert ? 0.0 : sgn * m;
					s_dy = vert ? sgn * m : 0.0;
					s_step = CCPoint(static_cast<float>(s_dx), static_cast<float>(s_dy));
					s_moved = 0;
					s_last = nullptr;
					s_on = true;
					this->moveObjectCall(EditCommand::SmallUp);
					s_on = false;
					s_noRound = false;
					s_dx = 0.0; s_dy = 0.0;
					if (s_moved <= 0) { this->fpFineShow(TL("Selecciona algo primero", "Select something first")); return; }
					const CCRect after = first->getObjectRect();
					const double f1 = F(static_cast<double>(after.getMidX()) - q.edges[0].oMidX, static_cast<double>(after.getMidY()) - q.edges[0].oMidY);
					const double expect = base + (std::isfinite(f1) ? f1 : f0 + s1 * m);
					std::string edges;
					int nModel = 0;
					for (auto& e : q.edges) {
						if (!edges.empty()) edges += ", ";
						edges += e.early ? TL("borde de antes", "before edge") : TL("borde de despues", "after edge");
						if (e.model) nModel++;
					}
					const char* dirTxt = d == 0 ? TL("arriba", "up") : d == 1 ? TL("abajo", "down") : d == 2 ? TL("izquierda", "left") : TL("derecha", "right");
					const std::string cbfTxt = exactAll ? fmt::format(fmt::runtime(TL("CBF exacto del click {} = {:.4f} (sale {})", "exact CBF of click {} = {:.4f} (shows {})")), q.click + 1, expect, fineShown(expect))
						: fmt::format(fmt::runtime(TL("CBF del click {} = {:.3f} +-0.001", "CBF of click {} = {:.3f} +-0.001")), q.click + 1, expect);
					this->fpFineShow(fmt::format(fmt::runtime(TL("{} {} frames: {:.5f} unid. | {} (analisis {:.3f}) | {}{}{}",
						"{} {} frames: {:.5f} units | {} (analysis {:.3f}) | {}{}{}")),
						dirTxt, kStepTxt[t / 4], m, cbfTxt, q.cbf, edges,
						nModel < static_cast<int>(q.edges.size()) ? TL(" (aprox: sin dos pruebas en ese paso)", " (approx: no two tries at that step)") : "",
						s_moved > 1 ? fmt::format(fmt::runtime(TL(" | {} objetos movidos igual", " | {} objects moved the same")), s_moved) : std::string()));
					// diagnostico en el log (para comprobarlo con el siguiente analisis)
					for (size_t i = 0; i < q.edges.size(); i++) {
						const auto& e = q.edges[i];
						log::info("flechas finas: click {} borde {} | medido {:.4f} modelo {} hitbox {} (pruebas {} y {} de {} en ese paso, separacion {:.5f} / {:.5f} / {:.5f}) | vy {:.3f} {} | objeto ({:.3f},{:.3f}) {:.2f}x{:.2f}",
							q.click, e.early ? "antes" : "despues", e.edgeSub, e.model ? "si" : "no", e.hb == 0 ? "girada" : e.hb == 1 ? "sin girar" : "sin girar 0.3", e.subA, e.subB, e.nFail,
							edgeDepth(e, e.edgeSub, 0.0, 0.0), edgeDepth(e, e.subA, 0.0, 0.0), edgeDepth(e, e.subB, 0.0, 0.0),
							e.vyF, e.above ? "encima" : "debajo", e.obj.getMidX(), e.obj.getMidY(), e.obj.size.width, e.obj.size.height);
						log::info("flechas finas: hitbox A ({:.4f},{:.4f}) ({:.4f},{:.4f}) ({:.4f},{:.4f}) ({:.4f},{:.4f}) | B ({:.4f},{:.4f}) ({:.4f},{:.4f}) ({:.4f},{:.4f}) ({:.4f},{:.4f})",
							e.boxA[0].x, e.boxA[0].y, e.boxA[1].x, e.boxA[1].y, e.boxA[2].x, e.boxA[2].y, e.boxA[3].x, e.boxA[3].y,
							e.boxB[0].x, e.boxB[0].y, e.boxB[1].x, e.boxB[1].y, e.boxB[2].x, e.boxB[2].y, e.boxB[3].x, e.boxB[3].y);
					}
					log::info("flechas finas: {} {} frames -> {:.6f} unid. | pendiente {:.4f} frames por unid. | CBF analisis {:.4f} (exacto {} {:.6f}), antes de mover {:.6f}, ahora {:.6f}",
						dirTxt, kStepTxt[t / 4], m, s1, q.cbf, exactAll ? "si" : "no", base, base + f0, expect);
					return;
				}
				if (vert) {
					this->fpFineShow(TL("Ahi el jugador casi no se mueve en vertical: no se puede ajustar el CBF moviendolo arriba o abajo", "The player barely moves vertically there: the CBF can't be tuned by moving it up or down"));
					return;
				}
			} else if (vert) {
				this->fpFineShow(why);
				return;
			}
		}
		if (s_frames && d >= 2) {
			// en frames: lo que se le pasa al juego es una referencia (cada objeto se mueve con su velocidad)
			s_stepFrames = d == 2 ? -st : st;
			GameObject* first = m_selectedObject;
			if (!first && m_selectedObjects && m_selectedObjects->count() > 0) first = typeinfo_cast<GameObject*>(m_selectedObjects->objectAtIndex(0));
			const double upf = first ? unitsPerFrameAt(m_editorLayer, first->getPosition(), nullptr) : kSpeeds[1] / 240.0;
			s_step = CCPoint(static_cast<float>(s_stepFrames * upf), 0.f);
		}
		s_moved = 0;
		s_last = nullptr;
		s_on = true;
		this->moveObjectCall(EditCommand::SmallUp);
		s_on = false;
		this->fpFineInfo(t / 4, d);
		s_stepFrames = 0.f;
	}

	// v0.58.7: "auto": abre la ventana para elegir el CBF y coloca el objeto ahi
	void onFpFineAuto(CCObject*) {
		GameObject* first = this->fpFineFirst();
		if (!first) { this->fpFineShow(TL("Selecciona el objeto que marca el borde (por ejemplo el pincho)", "Select the object that decides the edge (e.g. the spike)")); return; }
		// v0.58.8: con el modelo de caminos (todos los objetos que matan, donde estan ahora)
		if (!isHaz(first)) {
			// v0.59.0: lo que no mata al tocarlo cambia el camino (te apoyas, saltas o cambias de vehiculo con ello)
			this->fpFineShow(fmt::format(fmt::runtime(TL("Eso es {}: cambia el camino del jugador (no solo lo mata), asi que el auto no puede calcularlo sin volver a analizar. Funciona con pinchos, sierras y monstruos.",
				"That's {}: it changes the player's path (it doesn't just kill), so auto can't work it out without analyzing again. It works with spikes, saws and monsters.")), kindTxt(first)));
			return;
		}
		{
			auto pm = std::make_shared<PModel>();
			if (buildModel(m_editorLayer, first, this->fpFineSel(), *pm)) {
				const PW w = evalModel(*pm, 0.0, 0.0);
				if (std::isfinite(w.W)) {
					FPAutoInfo info;
					info.cur = w.W;
					info.exact = pm->exactAll;
					info.model = true;
					info.approxNow = w.approx;
					int shape = 0;
					for (const auto& c : pm->cur) if (c.o == first) { shape = c.shape; break; }
					info.title = fmt::format(fmt::runtime(TL("{} · {} · click {}", "{} · {} · click {}")), objName(shape), modeTxt(pm->P.mode), pm->P.click + 1);
					if (pm->nSel > 1) info.title += fmt::format(fmt::runtime(TL(" · {} objetos seleccionados", " · {} objects selected")), pm->nSel);
					info.edgeE = edgeWho(*pm, w.e);
					info.edgeL = edgeWho(*pm, w.l);
					const double def = std::round(w.W * 100.0) / 100.0;
					const float y0 = first->getPositionY();
					auto prev = [pm, y0](double T) {
						FPAutoPreview p;
						const PSolve r = solveModel(*pm, T, y0);
						if (!r.ok) {
							p.why = fmt::format(fmt::runtime(TL("Moviendo este objeto arriba o abajo el CBF va de {:.4f} a {:.4f}: asi no llega a {:.4f}.",
								"Moving this object up or down the CBF goes from {:.4f} to {:.4f}: it can't reach {:.4f} this way.")), r.wMin, r.wMax, T);
							return p;
						}
						p.ok = true; p.dy = r.dy; p.W = r.W; p.approx = r.approx;
						return p;
					};
					Ref<FPFineEditorUI> self = this;
					FPFineTargetPopup::open(info, def, prev, [self](double T) { if (self) self->fpFineAutoPlace(T); });
					return;
				}
				log::info("flechas finas: modelo de caminos sin borde ahora (antes {} / despues {}): se usa el de antes", w.e.sat ? "fuera" : "ok", w.l.sat ? "fuera" : "ok");
			} else {
				log::info("flechas finas: modelo de caminos no disponible: {}", pm->why);
			}
		}
		FPFineQuery q;
		double rate = 0.0;
		std::string why;
		if (!(this->fpFineQuery(first, q, rate, why) || !q.edges.empty())) { this->fpFineShow(why); return; }
		std::vector<double> r0, tg;
		double base = q.cbf;
		bool exactAll = false;
		fineModel(q, r0, tg, base, exactAll);
		const CCRect now = first->getObjectRect();
		const double f0 = fineF(q, r0, tg, static_cast<double>(now.getMidX()) - q.edges[0].oMidX, static_cast<double>(now.getMidY()) - q.edges[0].oMidY);
		if (!std::isfinite(f0)) { this->fpFineShow(TL("Ese objeto ya se movio demasiado desde el analisis: vuelve a analizar", "That object moved too much since the analysis: analyze again")); return; }
		const double cur = base + f0;
		const double def = std::round(cur * 100.0) / 100.0;
		FPAutoInfo info;
		info.cur = cur;
		info.exact = exactAll;
		info.model = false;
		info.title = fmt::format(fmt::runtime(TL("click {}", "click {}")), q.click + 1);
		Ref<FPFineEditorUI> self = this;
		FPFineTargetPopup::open(info, def, nullptr, [self](double T) { if (self) self->fpFineAutoPlace(T); });
	}

	void fpFineAutoPlace(double T) {
		GameObject* first = this->fpFineFirst();
		if (!first) { this->fpFineShow(TL("Selecciona algo primero", "Select something first")); return; }
		if (this->fpFineModelAuto(T)) return; // v0.58.8
		FPFineQuery q;
		double rate = 0.0;
		std::string why;
		if (!(this->fpFineQuery(first, q, rate, why) || !q.edges.empty())) { this->fpFineShow(why); return; }
		std::vector<double> r0, tg;
		double base = q.cbf;
		bool exactAll = false;
		fineModel(q, r0, tg, base, exactAll);
		const CCRect now = first->getObjectRect();
		const double d0x = static_cast<double>(now.getMidX()) - q.edges[0].oMidX;
		const double d0y = static_cast<double>(now.getMidY()) - q.edges[0].oMidY;
		auto F = [&](double mx, double my) { return fineF(q, r0, tg, mx, my); };
		const double f0 = F(d0x, d0y);
		if (!std::isfinite(f0)) { this->fpFineShow(TL("Ese objeto ya se movio demasiado desde el analisis: vuelve a analizar", "That object moved too much since the analysis: analyze again")); return; }
		const double cur = base + f0;
		const double need = T - cur;
		if (std::fabs(need) < 1e-7) { this->fpFineShow(fmt::format(fmt::runtime(TL("Ya esta en {:.4f}", "Already at {:.4f}")), cur)); return; }
		// eje: arriba/abajo si cambia el CBF; si no, de lado (solo si ahi cambia poco a poco)
		const double eps = 0.02;
		const double sy = (F(d0x, d0y + eps) - f0) / eps;
		const double sx = (F(d0x + eps, d0y) - f0) / eps;
		const bool vert = std::isfinite(sy) && std::fabs(sy) > 1e-4;
		if (!vert && !(std::isfinite(sx) && std::fabs(sx) > 0.01)) { this->fpFineShow(TL("Ese objeto no cambia el CBF poco a poco: no se puede colocar asi", "That object doesn't change the CBF gradually: it can't be placed this way")); return; }
		const double s1 = vert ? sy : sx;
		auto G = [&](double m) { return (vert ? F(d0x, d0y + m) : F(d0x + m, d0y)) - f0; };
		// secante desde la pendiente: G(m) = need
		double m0 = 0.0, g0 = 0.0, m1 = need / s1, g1 = G(m1);
		for (int i = 0; i < 12 && std::isfinite(g1) && std::fabs(g1 - need) > 1e-8; i++) {
			const double den = g1 - g0;
			if (std::fabs(den) < 1e-12) break;
			const double m2 = m1 + (need - g1) * (m1 - m0) / den;
			m0 = m1; g0 = g1; m1 = m2; g1 = G(m1);
		}
		if (!std::isfinite(g1) || !(std::fabs(m1) < 30.0)) { this->fpFineShow(TL("Para ese CBF habria que moverlo demasiado (o pasa a chocar en otro punto): prueba con un CBF mas cercano", "That CBF needs too big a move (or it would hit at another point): try a closer CBF")); return; }
		s_noRound = true;
		s_dx = vert ? 0.0 : m1;
		s_dy = vert ? m1 : 0.0;
		s_step = CCPoint(static_cast<float>(s_dx), static_cast<float>(s_dy));
		s_stepFrames = 0.f;
		s_moved = 0;
		s_last = nullptr;
		s_on = true;
		this->moveObjectCall(EditCommand::SmallUp);
		s_on = false;
		s_noRound = false;
		s_dx = 0.0; s_dy = 0.0;
		if (s_moved <= 0) { this->fpFineShow(TL("Selecciona algo primero", "Select something first")); return; }
		const CCRect after = first->getObjectRect();
		const double f1 = F(static_cast<double>(after.getMidX()) - q.edges[0].oMidX, static_cast<double>(after.getMidY()) - q.edges[0].oMidY);
		const double got = base + (std::isfinite(f1) ? f1 : f0 + g1);
		const char* dirTxt = vert ? (m1 > 0 ? TL("arriba", "up") : TL("abajo", "down")) : (m1 > 0 ? TL("a la derecha", "right") : TL("a la izquierda", "left"));
		std::string txt = exactAll
			? fmt::format(fmt::runtime(TL("Colocado: CBF exacto {:.4f} -> {:.4f} (al analizar sale {}) | movido {:.5f} unid. {}", "Placed: exact CBF {:.4f} -> {:.4f} (analysis shows {}) | moved {:.5f} units {}")),
				cur, got, fineShown(got), std::fabs(m1), dirTxt)
			: fmt::format(fmt::runtime(TL("Colocado: CBF {:.3f} -> {:.3f} +-0.001 | movido {:.5f} unid. {} | para que sea seguro: analiza con una macro de hasta 80 inputs y vuelve a pulsar auto", "Placed: CBF {:.3f} -> {:.3f} +-0.001 | moved {:.5f} units {} | to be sure: analyze with a macro of up to 80 inputs and press auto again")),
				cur, got, std::fabs(m1), dirTxt);
		if (s_moved > 1) txt += fmt::format(fmt::runtime(TL(" | {} objetos movidos igual", " | {} objects moved the same")), s_moved);
		this->fpFineShow(txt);
		log::info("flechas finas: auto -> objetivo {:.4f} | CBF analisis {:.4f} (exacto {} {:.6f}), antes {:.6f}, ahora {:.6f} | movido {:.6f} {} | pendiente {:.4f}",
			T, q.cbf, exactAll ? "si" : "no", base, cur, got, m1, vert ? "vertical" : "de lado", s1);
	}

	// v0.58.8: lo seleccionado (lo que mueve el juego al pulsar una flecha)
	std::vector<GameObject*> fpFineSel() {
		std::vector<GameObject*> v;
		if (m_selectedObjects && m_selectedObjects->count() > 0) {
			for (auto o : CCArrayExt<GameObject*>(m_selectedObjects)) if (o) v.push_back(o);
		} else if (m_selectedObject) {
			v.push_back(m_selectedObject);
		}
		return v;
	}

	// mueve lo seleccionado en vertical `dy` unidades (lo justo, sin redondear); false si no se movio nada
	bool fpFineMoveY(double dy) {
		s_noRound = true;
		s_dx = 0.0;
		s_dy = dy;
		s_step = CCPoint(0.f, static_cast<float>(dy));
		s_stepFrames = 0.f;
		s_moved = 0;
		s_last = nullptr;
		s_on = true;
		this->moveObjectCall(EditCommand::SmallUp);
		s_on = false;
		s_noRound = false;
		s_dx = 0.0; s_dy = 0.0;
		return s_moved > 0;
	}

	// v0.58.8: "auto" con el modelo de caminos. true si lo resolvio (o ya aviso de por que no se puede)
	bool fpFineModelAuto(double T) {
		GameObject* first = this->fpFineFirst();
		if (!first) return false;
		PModel m;
		if (!buildModel(m_editorLayer, first, this->fpFineSel(), m)) { log::info("flechas finas: modelo de caminos no disponible: {}", m.why); return false; }
		const PW w0 = evalModel(m, 0.0, 0.0);
		if (!std::isfinite(w0.W)) { log::info("flechas finas: modelo de caminos sin borde ahora: se usa el de antes"); return false; }
		const double W0 = w0.W;
		const PSolve r = solveModel(m, T, first->getPositionY());
		if (!r.ok) {
			this->fpFineShow(fmt::format(fmt::runtime(TL("Moviendo este objeto arriba o abajo el CBF va de {:.4f} a {:.4f}: {:.4f} no se alcanza asi (borde de antes: {}; de despues: {})",
				"Moving this object up or down the CBF goes from {:.4f} to {:.4f}: {:.4f} can't be reached this way (before edge: {}; after edge: {})")),
				r.wMin, r.wMax, T, edgeWho(m, w0.e), edgeWho(m, w0.l)));
			log::info("flechas finas: auto (modelo) -> objetivo {:.4f} no se alcanza | ahora {:.6f} | rango {:.6f} a {:.6f}", T, W0, r.wMin, r.wMax);
			return true;
		}
		if (std::fabs(r.dy) < 1e-9) { this->fpFineShow(fmt::format(fmt::runtime(TL("Ya esta en {:.4f}", "Already at {:.4f}")), W0)); return true; }
		const double dy = r.dy;
		s_intent.erase(first); // que vaya justo a ese float (sin la posicion pedida de antes)
		if (!this->fpFineMoveY(dy)) { this->fpFineShow(TL("Selecciona algo primero", "Select something first")); return true; }
		// lo que queda de verdad (la posicion es un float)
		PModel m2;
		double got = std::nan("");
		PW w1;
		const PModel* ma = &m;
		if (buildModel(m_editorLayer, first, this->fpFineSel(), m2)) { w1 = evalModel(m2, 0.0, 0.0); got = w1.W; if (std::isfinite(got)) ma = &m2; }
		if (!std::isfinite(got)) { w1 = r.w; got = r.W; }
		const char* dirTxt = dy > 0 ? TL("arriba", "up") : TL("abajo", "down");
		std::string txt = m.exactAll
			? fmt::format(fmt::runtime(TL("Colocado: CBF exacto {:.4f} -> {:.4f} (al analizar sale {}) | movido {:.5f} unid. {}", "Placed: exact CBF {:.4f} -> {:.4f} (analysis shows {}) | moved {:.5f} units {}")),
				W0, got, fineShown(got), std::fabs(dy), dirTxt)
			: fmt::format(fmt::runtime(TL("Colocado: CBF {:.4f} -> {:.4f} +-0.001 (sin bordes exactos: analiza con una macro de hasta 80 inputs) | movido {:.5f} unid. {}", "Placed: CBF {:.4f} -> {:.4f} +-0.001 (no exact edges: analyze with a macro of up to 80 inputs) | moved {:.5f} units {}")),
				W0, got, std::fabs(dy), dirTxt);
		if (w1.approx) txt += TL(" | aproximado: analiza otra vez y pulsa auto para dejarlo justo", " | approximate: analyze again and press auto to make it exact");
		const bool selE = w1.e.rect >= 0 && w1.e.rect < static_cast<int>(ma->cur.size()) && ma->cur[static_cast<size_t>(w1.e.rect)].sel;
		const bool selL = w1.l.rect >= 0 && w1.l.rect < static_cast<int>(ma->cur.size()) && ma->cur[static_cast<size_t>(w1.l.rect)].sel;
		if (!selE && !selL) txt += TL(" | ojo: ahora ningun borde lo decide este objeto", " | note: no edge is decided by this object now");
		if (m.nSel > m.nSelHaz) txt += TL(" | lo que no mata al tocarlo se movio igual pero no entra en la cuenta", " | selected objects that don't kill moved too but aren't in the calculation");
		this->fpFineShow(txt);
		log::info("flechas finas: auto (modelo de caminos) -> objetivo {:.4f} | click {} {} | CBF analisis {:.4f} (exacto {} {:.6f}) | ahora {:.6f} -> {:.6f}{} | movido {:.7f} vertical",
			T, m.P.click, m.P.mode, m.P.cbf, m.exactAll ? "si" : "no", m.exactAll ? m.P.hiEx - m.P.loEx : m.P.cbf, W0, got, w1.approx ? " (aprox)" : "", dy);
		log::info("flechas finas: modelo | pruebas {} antes / {} despues | objetos analisis {} (no matan {}), ahora {} (sierras {}, girados {}) | ajuste {:+.6f} / {:+.6f} | hitbox jugador {:.2f}x{:.2f} (x{:.2f}){} | fuera del tick: {}",
			m.sd[0].pr.size(), m.sd[1].pr.size(), m.an.size(), m.nonLethal.size(), m.cur.size(), m.nSaw, m.nRot, m.sd[0].off, m.sd[1].off,
			m.sd[0].box.hw * 2.0, m.sd[0].box.hh * 2.0, m.boxScale, m.sd[0].box.obb ? " con caja girada" : "", m.shift ? "camino desplazado" : "alargado (aprox)");
		log::info("flechas finas: modelo | borde antes {} -> {} | despues {} -> {} | movidos desde el analisis:{}",
			bindTxt(m, w0.e), bindTxt(*ma, w1.e), bindTxt(m, w0.l), bindTxt(*ma, w1.l), movedTxt(*ma));
		return true;
	}

	// v0.58.8: flechas de frames arriba y abajo con el modelo de caminos. true si lo resolvio
	bool fpFineModelArrow(int t, int d) {
		GameObject* first = this->fpFineFirst();
		if (!first) return false;
		PModel m;
		if (!buildModel(m_editorLayer, first, this->fpFineSel(), m)) { log::info("flechas finas: modelo de caminos no disponible: {}", m.why); return false; }
		const PW w0 = evalModel(m, 0.0, 0.0);
		if (!std::isfinite(w0.W)) return false;
		const double W0 = w0.W;
		const double st = static_cast<double>(kSteps[t / 4]);
		const double sgn = d == 0 ? 1.0 : -1.0;
		auto Gd = [&](double mv) { const double w = evalModel(m, 0.0, sgn * mv).W; return std::isfinite(w) ? std::fabs(w - W0) : std::nan(""); };
		double prev = 0.0, hit = std::nan("");
		for (int k = 0; k < 60; k++) {
			const double mv = 0.0002 * std::pow(1.35, k);
			if (mv > 8.0) break;
			const double gch = Gd(mv);
			if (!std::isfinite(gch)) break;
			if (gch >= st) { hit = mv; break; }
			prev = mv;
		}
		if (!std::isfinite(hit)) {
			this->fpFineShow(fmt::format(fmt::runtime(TL("Hacia {} este pincho no cambia el CBF {} frames (borde de antes: {}; de despues: {})", "Moving it {} this spike doesn't change the CBF by {} frames (before edge: {}; after edge: {})")),
				d == 0 ? TL("arriba", "up") : TL("abajo", "down"), kStepTxt[t / 4], bindTxt(m, w0.e), bindTxt(m, w0.l)));
			return true;
		}
		double a = prev, b = hit;
		for (int i = 0; i < 70; i++) {
			const double mm = (a + b) * 0.5;
			const double gch = Gd(mm);
			if (std::isfinite(gch) && gch < st) a = mm; else b = mm;
		}
		const double mv = (a + b) * 0.5;
		if (!this->fpFineMoveY(sgn * mv)) { this->fpFineShow(TL("Selecciona algo primero", "Select something first")); return true; }
		PModel m2;
		double got = std::nan("");
		if (buildModel(m_editorLayer, first, this->fpFineSel(), m2)) got = evalModel(m2, 0.0, 0.0).W;
		if (!std::isfinite(got)) got = evalModel(m, 0.0, sgn * mv).W;
		const char* dirTxt = d == 0 ? TL("arriba", "up") : TL("abajo", "down");
		const std::string cbfTxt = m.exactAll
			? fmt::format(fmt::runtime(TL("CBF exacto {:.4f} -> {:.4f} (sale {})", "exact CBF {:.4f} -> {:.4f} (shows {})")), W0, got, fineShown(got))
			: fmt::format(fmt::runtime(TL("CBF {:.4f} -> {:.4f} +-0.001", "CBF {:.4f} -> {:.4f} +-0.001")), W0, got);
		this->fpFineShow(fmt::format(fmt::runtime(TL("{} {} frames: {:.5f} unid. | {}{}", "{} {} frames: {:.5f} units | {}{}")),
			dirTxt, kStepTxt[t / 4], mv, cbfTxt,
			s_moved > 1 ? fmt::format(fmt::runtime(TL(" | {} objetos movidos igual", " | {} objects moved the same")), s_moved) : std::string()));
		log::info("flechas finas: {} {} frames (modelo de caminos) -> {:.7f} unid. | click {} | ahora {:.6f} -> {:.6f} | borde antes {} | despues {} | ajuste {:+.6f} / {:+.6f}",
			dirTxt, kStepTxt[t / 4], mv, m.P.click, W0, got, bindTxt(m, w0.e), bindTxt(m, w0.l), m.sd[0].off, m.sd[1].off);
		return true;
	}

	GameObject* fpFineFirst() {
		GameObject* first = m_selectedObject;
		if (!first && m_selectedObjects && m_selectedObjects->count() > 0) first = typeinfo_cast<GameObject*>(m_selectedObjects->objectAtIndex(0));
		return first;
	}

	// v0.58.3: del ultimo analisis, que bordes decide este objeto y cuanto cambia el CBF por unidad que sube
	bool fpFineQuery(GameObject* obj, FPFineQuery& q, double& rate, std::string& why) {
		GJGameLevel* lvl = m_editorLayer ? m_editorLayer->m_level : nullptr;
		const int id = lvl ? lvl->m_levelID.value() : -1;
		const std::string name = lvl ? std::string(lvl->m_levelName) : std::string();
		q = fpFineEdgesFor(id, name, obj->getObjectRect());
		if (!q.levelOk) { why = TL("Analiza este nivel primero: las flechas de frames de arriba y abajo usan el ultimo analisis", "Analyze this level first: the up and down frame arrows use the last analysis"); return false; }
		if (!q.hasCbf) { why = TL("El ultimo analisis no tiene decimales: activa CBF con decimales y vuelve a analizar", "The last analysis has no decimals: turn on CBF decimals and analyze again"); return false; }
		if (q.edges.empty()) { why = TL("Este objeto no marca ningun borde en el ultimo analisis (o lo moviste mas de 10 unidades desde entonces)", "This object doesn't decide any edge in the last analysis (or you moved it more than 10 units since)"); return false; }
		rate = 0.0;
		// por frame de 1/240: si el camino guardo los pasos de otro tamano, se ajusta con lo que avanzaba de lado
		const double upf = unitsPerFrameAt(m_editorLayer, obj->getPosition(), nullptr);
		for (auto& e : q.edges) {
			if (std::fabs(e.dxF) > 0.2 * upf && std::fabs(std::fabs(e.dxF) - upf) > 0.02 * upf) e.vyF *= upf / std::fabs(e.dxF);
		}
		for (auto& e : q.edges) {
			const double v = std::fabs(e.vyF);
			if (v < 1e-4) continue;
			rate += (e.above ? -1.0 : 1.0) / v;
		}
		if (std::fabs(rate) < 1e-6) { why = TL("Ahi el jugador casi no se mueve en vertical: no se puede ajustar el CBF moviendolo arriba o abajo", "The player barely moves vertically there: the CBF can't be tuned by moving it up or down"); return false; }
		return true;
	}

	// v0.58.1: cambia izquierda y derecha entre unidades y frames
	void onFpFineMode(CCObject*) {
		s_frames = !s_frames;
		Mod::get()->setSavedValue<bool>("flechas-en-frames", s_frames);
		this->fpFineLabels();
		this->fpPanelLabels();
		this->fpFineShow(s_frames ? TL("Flechas en frames: arriba y abajo cambian el CBF (con el ultimo analisis); de lado, lo que avanza el jugador", "Arrows in frames: up and down change the CBF (with the last analysis); sideways, what the player travels")
		                          : TL("Flechas en unidades", "Arrows in units"));
	}

	void fpFineLabels() {
		for (size_t i = 0; i < m_fields->hLabels.size(); i++) {
			auto l = m_fields->hLabels[i];
			if (!l) continue;
			const int s = static_cast<int>(i / 2);
			if (s < 0 || s >= 4) continue;
			l->setString(s_frames ? fmt::format("{}f", kStepTxt[s]).c_str() : kStepTxt[s]);
			auto parent = l->getParent();
			const float w = parent ? parent->getContentSize().width : 40.f;
			l->limitLabelWidth(std::max(10.f, w * 0.8f), 0.34f, 0.05f);
		}
		for (size_t i = 0; i < m_fields->vLabels.size(); i++) {
			auto l = m_fields->vLabels[i];
			if (!l) continue;
			const int s = static_cast<int>(i / 2);
			if (s < 0 || s >= 4) continue;
			l->setString(s_frames ? fmt::format("{}f", kStepTxt[s]).c_str() : kStepTxt[s]);
			auto parent = l->getParent();
			const float w = parent ? parent->getContentSize().width : 40.f;
			l->limitLabelWidth(std::max(10.f, w * 0.8f), 0.34f, 0.05f);
		}
		if (auto l = m_fields->modeLabel) {
			l->setString(s_frames ? "frames" : TL("unid.", "units"));
			l->setColor(s_frames ? ccColor3B{120, 255, 120} : ccColor3B{255, 255, 255});
			auto parent = l->getParent();
			const float w = parent ? parent->getContentSize().width : 40.f;
			l->limitLabelWidth(std::max(10.f, w * 0.85f), 0.34f, 0.05f);
		}
	}

	void fpFineInfo(int s, int d) {
		std::string txt;
		if (s_moved <= 0) {
			txt = TL("Selecciona algo primero", "Select something first");
		} else if (s_moved == 1 && s_last && s_stepFrames != 0.f && s_lastUpf > 0.0) {
			// v0.58.1: en frames
			const CCPoint p = s_last->getPosition();
			int k = -1;
			unitsPerFrameAt(m_editorLayer, p, &k);
			txt = fmt::format(fmt::runtime(TL("x {:.4f}   {}{} frames = {:.5f} unid. a {}", "x {:.4f}   {}{} frames = {:.5f} units at {}")),
				s_lastWant.x, s_stepFrames < 0.f ? "-" : "+", kStepTxt[s], std::fabs(s_stepFrames) * s_lastUpf, k >= 0 ? kSpeedTxt[k] : "?");
			const double errF = (static_cast<double>(p.x) - s_lastWant.x) / s_lastUpf;
			if (std::fabs(errF) > 0.0002)
				txt += fmt::format(fmt::runtime(TL("   (el juego lo deja a {:+.4f} frames de lo pedido: aqui el paso mas fino es {:.4f} unid.)",
					"   (the game keeps it {:+.4f} frames off: the finest step here is {:.4f} units)")), errF, stepAt(p.x));
			// v0.58.3: de lado el decimal no cambia poco a poco; cuanto falta para que salte (desde el analisis)
			FPFineQuery q;
			double rate = 0.0;
			std::string why;
			if (this->fpFineQuery(s_last, q, rate, why) || (!q.edges.empty())) {
				const double v = s_lastUpf;
				const double movedX = static_cast<double>(s_last->getObjectRect().getMidX()) - static_cast<double>(q.edges[0].oMidX);
				double right = 1e9, left = 1e9;
				for (auto& e : q.edges) {
					const double ovR = static_cast<double>(e.pMaxX) - static_cast<double>(e.oMinX); // hasta que ese paso deja de tocarlo
					const double ovL = static_cast<double>(e.oMaxX) - static_cast<double>(e.pMinX);
					right = std::min(right, ovR - movedX);
					const double prevIn = v - ovR > 0.0 ? v - ovR : 1e9; // el paso de antes empieza a tocarlo
					left = std::min(left, std::min(prevIn, ovL) + movedX);
				}
				if (right > -0.0005 && left > -0.0005 && right < 1e8 && left < 1e8)
					txt += fmt::format(fmt::runtime(TL(" | de lado el decimal no cambia poco a poco: puede saltar al moverlo unos {:.3f} mas a la derecha o {:.3f} a la izquierda (para los decimales usa arriba y abajo)",
						" | sideways the decimal doesn't change gradually: it may jump after about {:.3f} more to the right or {:.3f} to the left (use up and down for decimals)")),
						std::max(0.0, right), std::max(0.0, left));
				else
					txt += TL(" | ya cruzo un punto de revision: vuelve a analizar", " | it already crossed a check point: analyze again");
			} else {
				txt += TL(" | de lado el decimal casi nunca cambia poco a poco (el juego mira cada frame): para los decimales usa arriba y abajo",
					" | sideways the decimal rarely changes gradually (the game checks once per frame): use up and down for decimals");
			}
		} else if (s_moved == 1 && s_last) {
			const CCPoint p = s_last->getPosition();
			txt = fmt::format("x {:.3f}   y {:.3f}", s_lastWant.x, s_lastWant.y);
			const bool offX = std::fabs(static_cast<double>(p.x) - s_lastWant.x) > 0.0002;
			const bool offY = std::fabs(static_cast<double>(p.y) - s_lastWant.y) > 0.0002;
			if (offX || offY) {
				const float v = offX ? p.x : p.y;
				txt += fmt::format(fmt::runtime(TL("   (el juego lo deja en {} {:.4f}: aqui el paso mas fino es {:.4f})",
					"   (the game keeps {} {:.4f}: the finest step here is {:.4f})")), offX ? "x" : "y", v, stepAt(v));
			}
		} else {
			const char* dir = d == 0 ? TL("arriba", "up") : d == 1 ? TL("abajo", "down") : d == 2 ? TL("a la izquierda", "left") : TL("a la derecha", "right");
			txt = fmt::format(fmt::runtime(TL("{} objetos: {}{} {}", "{} objects: {}{} {}")), s_moved, kStepTxt[s], s_stepFrames != 0.f ? " frames" : "", dir);
		}
		this->fpFineShow(txt);
	}

	// v0.59.0: el aviso como las tarjetas del mod (fondo oscuro, fuente del mod, en varias lineas si hace falta)
	void fpFineShow(std::string const& txt) {
		if (auto old = m_fields->info) { old->stopAllActions(); old->removeFromParent(); m_fields->info = nullptr; }
		const CCSize ws = CCDirector::get()->getWinSize();
		const float maxW = std::min(ws.width - 60.f, 470.f);
		auto para = fpUiParagraph(txt, false, 10.5f, maxW, {232, 238, 250});
		if (!para) return;
		const CCSize ps = para->getContentSize();
		// el ancho de la linea mas larga (el parrafo ocupa siempre maxW)
		float lw = 0.f;
		for (auto ch : CCArrayExt<CCNode*>(para->getChildren())) lw = std::max(lw, ch->getContentSize().width * ch->getScale());
		const float w = std::max(60.f, lw) + 20.f, h = ps.height + 12.f;
		auto card = CCNode::create();
		card->setID("fine-move-info"_spr);
		card->setContentSize({w, h});
		card->setAnchorPoint({0.5f, 0.f});
		card->ignoreAnchorPointForPosition(false);
		card->setPosition({ws.width / 2.f, m_toolbarHeight + 6.f});
		auto bg = cocos2d::extension::CCScale9Sprite::create("square02_small.png");
		bg->setContentSize({w, h});
		bg->setAnchorPoint({0.f, 0.f});
		bg->setOpacity(190);
		bg->setColor({0, 0, 0});
		card->addChild(bg);
		auto bar = CCLayerColor::create({255, 214, 79, 255}, 3.f, h - 10.f);
		bar->setPosition({5.f, 5.f});
		card->addChild(bar);
		para->setAnchorPoint({0.f, 0.f});
		para->setPosition({13.f, 6.f});
		card->addChild(para);
		this->addChild(card, 1000);
		m_fields->info = card;
		const float stay = std::clamp(2.2f + static_cast<float>(txt.size()) / 60.f, 2.5f, 7.f);
		auto fade = [stay](CCNode* n) { n->runAction(CCSequence::create(CCDelayTime::create(stay), CCFadeOut::create(0.6f), nullptr)); };
		fade(bg);
		fade(bar);
		for (auto ch : CCArrayExt<CCNode*>(para->getChildren())) fade(ch);
		// sin Ref: la tarjeta es hija de la ventana del editor (si se cierra, se va con ella y esto no llega a correr)
		FPFineEditorUI* self = this;
		card->runAction(CCSequence::create(CCDelayTime::create(stay + 0.65f), CallFuncExt::create([self, card] {
			if (self->m_fields->info == card) self->m_fields->info = nullptr;
			card->removeFromParent();
		}), nullptr));
	}
};

class $modify(FPFineSaveObject, GameObject) {
	std::string getSaveString(GJBaseGameLayer* layer) { // v0.61.14: Geode 6 quito gd::string
		std::string s = GameObject::getSaveString(layer);
		std::string fixed;
		if (fixSave(this, std::string_view(s.c_str(), s.size()), fixed)) return std::string(fixed);
		return s;
	}
};
