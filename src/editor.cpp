// @seccion editor | Ventana del editor (panel, bloques y codigo)
// @explica Aqui esta toda la ventana "Editor del mod" que se abre desde el menu de pausa: las
// @explica pestanas de ajustes, el modo mover, los bloques de reglas y la pestana de codigo
// @explica (lista de partes, abrir en el editor de texto y compilar).
#define NOMINMAX
#include "tun.hpp"
#include "fppath.hpp" // v0.61.14
#include "cmp.hpp"
#include "toast.hpp"
#include <Geode/ui/SliderNode.hpp>
#include <Geode/ui/ColorPickPopup.hpp>
#include <Geode/ui/TextInput.hpp>
#include <Geode/ui/TextArea.hpp>
#include <Geode/ui/MDPopup.hpp>
#include <Geode/ui/Popup.hpp>
#include <Geode/utils/web.hpp>
#include <Geode/utils/file.hpp>
#include <Geode/utils/cocos.hpp>
#include <Geode/binding/PauseLayer.hpp>
#include <Geode/binding/PlayLayer.hpp>
#include <Geode/binding/PlayerObject.hpp>
#include <atomic>
#include <chrono>
#include <fstream>
#include <functional>
#include <mutex>
#include <regex>
#include <sstream>
#include <thread>
#ifdef GEODE_IS_WINDOWS
#include <Windows.h>
#include <shellapi.h>
#pragma comment(lib, "shell32.lib")
#pragma comment(lib, "advapi32.lib")
#endif

namespace {

// ------------------------------------------------------------------------------------------
// Piezas de dibujo: botones planos, chips de bloques, cuadros
// ------------------------------------------------------------------------------------------
const ccColor3B kWhite = {255, 255, 255};
const ccColor3B kGray = {170, 170, 180};
const ccColor3B kBlue = {55, 115, 225};
const ccColor3B kGreen = {40, 160, 85};
const ccColor3B kOrange = {225, 135, 40};
const ccColor3B kDark = {48, 48, 60};
const ccColor3B kRed = {200, 60, 60};

ccColor4F c4(ccColor3B c, float a = 1.f) { return {c.r / 255.f, c.g / 255.f, c.b / 255.f, a}; }
ccColor3B darker(ccColor3B c) { return {(GLubyte)(c.r * 0.55f), (GLubyte)(c.g * 0.55f), (GLubyte)(c.b * 0.55f)}; }

void rectDraw(CCDrawNode* d, float x, float y, float w, float h, ccColor4F fill, float bw, ccColor4F border) {
	CCPoint q[4] = {{x, y}, {x + w, y}, {x + w, y + h}, {x, y + h}};
	d->drawPolygon(q, 4, fill, bw, border);
}

CCLabelBMFont* label(std::string const& t, const char* font, float sc, ccColor3B c = kWhite, CCPoint anchor = {0.f, 0.5f}) {
	auto l = CCLabelBMFont::create(t.c_str(), font);
	l->setScale(sc);
	l->setColor(c);
	l->setAnchorPoint(anchor);
	return l;
}

// Boton plano (rectangulo de color con texto), con ancho fijo o ajustado al texto.
CCNode* flatSprite(std::string const& t, ccColor3B fill, float w = 0.f, float h = 18.f, float sc = 0.32f) {
	auto l = label(t, "bigFont.fnt", sc, kWhite, {0.5f, 0.5f});
	if (w <= 0.f) w = l->getScaledContentWidth() + 12.f;
	else if (l->getScaledContentWidth() > w - 8.f) l->setScale(sc * (w - 8.f) / l->getScaledContentWidth());
	auto node = CCNode::create();
	node->setContentSize({w, h});
	node->setAnchorPoint({0.5f, 0.5f});
	auto d = CCDrawNode::create();
	rectDraw(d, 0.f, 0.f, w, h, c4(fill), 0.8f, c4(darker(fill)));
	node->addChild(d);
	l->setPosition({w / 2.f, h / 2.f + 0.5f});
	node->addChild(l);
	return node;
}

CCMenuItemSpriteExtra* flatBtn(std::string const& t, ccColor3B fill, float w, std::function<void()> cb, float h = 18.f, float sc = 0.32f) {
	auto b = CCMenuItemExt::createSpriteExtra(flatSprite(t, fill, w, h, sc), [cb](CCMenuItemSpriteExtra*) { if (cb) cb(); });
	b->m_scaleMultiplier = 1.06f;
	return b;
}

CCNode* swatch(ccColor4F c, float s = 16.f) {
	auto node = CCNode::create();
	node->setContentSize({s, s});
	node->setAnchorPoint({0.5f, 0.5f});
	auto d = CCDrawNode::create();
	// cuadros de fondo para que se vea la transparencia
	rectDraw(d, 0.f, 0.f, s, s, {0.3f, 0.3f, 0.3f, 1.f}, 0.f, {0, 0, 0, 0});
	rectDraw(d, 0.f, 0.f, s / 2.f, s / 2.f, {0.55f, 0.55f, 0.55f, 1.f}, 0.f, {0, 0, 0, 0});
	rectDraw(d, s / 2.f, s / 2.f, s / 2.f, s / 2.f, {0.55f, 0.55f, 0.55f, 1.f}, 0.f, {0, 0, 0, 0});
	rectDraw(d, 0.f, 0.f, s, s, c, 1.f, {1.f, 1.f, 1.f, 0.9f});
	node->addChild(d);
	return node;
}

SimpleTextArea* textArea(std::string const& t, float sc, float w, ccColor3B c = kGray, int maxLines = 2) {
	auto a = SimpleTextArea::create(t, "chatFont.fnt", sc, w);
	a->setColor({c.r, c.g, c.b, 255});
	if (maxLines > 0) a->setMaxLines(maxLines);
	a->setAnchorPoint({0.f, 1.f});
	return a;
}

ccColor4F fromB(ccColor4B c) { return {c.r / 255.f, c.g / 255.f, c.b / 255.f, c.a / 255.f}; }
ccColor4B toB(ccColor4F c) { return {(GLubyte)std::lround(c.r * 255), (GLubyte)std::lround(c.g * 255), (GLubyte)std::lround(c.b * 255), (GLubyte)std::lround(c.a * 255)}; }

void note(std::string const& t, NotificationIcon icon = NotificationIcon::Info) {
	fptoast::show(t, icon, 2.5f); // v0.56.0
}

// ------------------------------------------------------------------------------------------
// Ventanitas: elegir una opcion, elegir un numero, escribir un texto
// ------------------------------------------------------------------------------------------
class ChoicePopup : public geode::Popup {
	std::vector<std::pair<std::string, std::string>> m_opts;
	std::function<void(int)> m_cb;
	int m_cur = -1;
	bool init(std::string const& title, std::vector<std::pair<std::string, std::string>> opts, int cur, std::function<void(int)> cb) {
		m_opts = std::move(opts); m_cb = std::move(cb); m_cur = cur;
		const float rowH = 22.f;
		const float H = std::min(300.f, 56.f + rowH * m_opts.size());
		if (!Popup::init(400.f, H, "square02_small.png")) return false;
		if (m_bgSprite) m_bgSprite->setOpacity(245);
		if (auto x = ButtonSprite::create("X", "bigFont.fnt", "GJ_button_04.png")) this->setCloseButtonSpr(x, 0.55f);
		this->setTitle(title, "bigFont.fnt", 0.42f, 16.f);
		auto menu = CCMenu::create();
		menu->setPosition({0.f, 0.f});
		m_mainLayer->addChild(menu);
		float y = H - 42.f;
		for (int i = 0; i < static_cast<int>(m_opts.size()); i++) {
			auto b = flatBtn(m_opts[i].first, i == m_cur ? kBlue : kDark, 110.f, [this, i] { auto cb = m_cb; this->onClose(nullptr); if (cb) cb(i); });
			b->setPosition({72.f, y});
			menu->addChild(b);
			auto h = textArea(m_opts[i].second, 0.42f, 260.f, kGray, 2);
			h->setPosition({134.f, y + 9.f});
			m_mainLayer->addChild(h);
			y -= rowH;
		}
		return true;
	}
public:
	static void open(std::string const& title, std::vector<std::pair<std::string, std::string>> opts, int cur, std::function<void(int)> cb) {
		auto r = new ChoicePopup();
		if (r->init(title, std::move(opts), cur, std::move(cb))) { r->autorelease(); r->Popup::show(); }
		else delete r;
	}
};

class NumberPopup : public geode::Popup {
	float m_lo = 0, m_hi = 1, m_step = 0.1f, m_val = 0;
	std::function<void(float)> m_cb;
	CCLabelBMFont* m_lbl = nullptr;
	SliderNode* m_slider = nullptr;
	bool m_fromSlider = false; // el deslizador avisa tambien cuando se le pone un valor: evita el bucle sin fin
	void setVal(float v) {
		v = std::clamp(v, m_lo, m_hi);
		if (m_step > 0.f) v = m_lo + std::round((v - m_lo) / m_step) * m_step;
		m_val = std::clamp(v, m_lo, m_hi);
		if (m_lbl) m_lbl->setString(m_step >= 1.f ? fmt::format("{:.0f}", m_val).c_str() : fmt::format("{:.2f}", m_val).c_str());
		if (m_slider && !m_fromSlider) {
			m_fromSlider = true;
			m_slider->setValue(m_val);
			m_fromSlider = false;
		}
	}
	bool init(std::string const& title, std::string const& help, float lo, float hi, float step, float val, std::function<void(float)> cb) {
		m_lo = lo; m_hi = hi; m_step = step; m_cb = std::move(cb);
		if (!Popup::init(320.f, 150.f, "square02_small.png")) return false;
		if (m_bgSprite) m_bgSprite->setOpacity(245);
		if (auto x = ButtonSprite::create("X", "bigFont.fnt", "GJ_button_04.png")) this->setCloseButtonSpr(x, 0.55f);
		this->setTitle(title, "bigFont.fnt", 0.42f, 16.f);
		auto h = textArea(help, 0.45f, 290.f, kGray, 2);
		h->setPosition({15.f, 120.f});
		m_mainLayer->addChild(h);
		m_slider = SliderNode::create([this](SliderNode*, float v) {
			if (m_fromSlider) return;
			m_fromSlider = true;
			this->setVal(v);
			m_fromSlider = false;
		});
		m_slider->setMin(lo); m_slider->setMax(hi);
		m_slider->setContentSize({180.f, 10.f});
		m_slider->setAnchorPoint({0.5f, 0.5f});
		m_slider->setPosition({140.f, 72.f});
		m_mainLayer->addChild(m_slider);
		m_lbl = label("", "bigFont.fnt", 0.45f, kWhite, {0.f, 0.5f});
		m_lbl->setPosition({245.f, 72.f});
		m_mainLayer->addChild(m_lbl);
		auto menu = CCMenu::create();
		menu->setPosition({0.f, 0.f});
		m_mainLayer->addChild(menu);
		auto minus = flatBtn("-", kDark, 22.f, [this] { setVal(m_val - m_step); });
		minus->setPosition({30.f, 72.f}); menu->addChild(minus);
		auto plus = flatBtn("+", kDark, 22.f, [this] { setVal(m_val + m_step); });
		plus->setPosition({290.f, 72.f}); menu->addChild(plus);
		auto ok = flatBtn("Aceptar", kGreen, 90.f, [this] { auto cb = m_cb; float v = m_val; this->onClose(nullptr); if (cb) cb(v); });
		ok->setPosition({160.f, 26.f}); menu->addChild(ok);
		setVal(val);
		return true;
	}
public:
	static void open(std::string const& title, std::string const& help, float lo, float hi, float step, float val, std::function<void(float)> cb) {
		auto r = new NumberPopup();
		if (r->init(title, help, lo, hi, step, val, std::move(cb))) { r->autorelease(); r->Popup::show(); }
		else delete r;
	}
};

class TextPopup : public geode::Popup {
	TextInput* m_in = nullptr;
	std::function<void(std::string)> m_cb;
	bool init(std::string const& title, std::string const& val, std::function<void(std::string)> cb) {
		m_cb = std::move(cb);
		if (!Popup::init(300.f, 120.f, "square02_small.png")) return false;
		if (m_bgSprite) m_bgSprite->setOpacity(245);
		if (auto x = ButtonSprite::create("X", "bigFont.fnt", "GJ_button_04.png")) this->setCloseButtonSpr(x, 0.55f);
		this->setTitle(title, "bigFont.fnt", 0.42f, 16.f);
		m_in = TextInput::create(240.f, "Escribe aqui", "chatFont.fnt");
		m_in->setCommonFilter(CommonFilter::Any);
		m_in->setMaxCharCount(40);
		m_in->setString(val);
		m_in->setPosition({150.f, 66.f});
		m_mainLayer->addChild(m_in);
		auto menu = CCMenu::create();
		menu->setPosition({0.f, 0.f});
		m_mainLayer->addChild(menu);
		auto ok = flatBtn("Aceptar", kGreen, 90.f, [this] { auto cb = m_cb; std::string v = m_in->getString(); this->onClose(nullptr); if (cb) cb(v); });
		ok->setPosition({150.f, 24.f}); menu->addChild(ok);
		return true;
	}
public:
	static void open(std::string const& title, std::string const& val, std::function<void(std::string)> cb) {
		auto r = new TextPopup();
		if (r->init(title, val, std::move(cb))) { r->autorelease(); r->Popup::show(); }
		else delete r;
	}
};

// ------------------------------------------------------------------------------------------
// Codigo: carpeta, partes (secciones), editor de texto, herramientas y compilacion
// ------------------------------------------------------------------------------------------
std::filesystem::path srcDir() { return fpp::geodeDir() / "fp-src"; }
std::filesystem::path backupDir() { return fpp::geodeDir() / "fp-backups"; }

struct Section { std::filesystem::path file; int line = 0; std::string id, title, explain; };

std::vector<Section> scanSections() {
	std::vector<Section> out;
	std::error_code ec;
	std::vector<std::filesystem::path> files;
	for (auto& e : std::filesystem::directory_iterator(srcDir() / "src", ec)) {
		auto ext = e.path().extension();
		if (ext == ".cpp" || ext == ".hpp") files.push_back(e.path());
	}
	std::sort(files.begin(), files.end());
	for (auto& f : files) {
		std::ifstream in(f);
		std::string line;
		int n = 0;
		Section* cur = nullptr;
		while (std::getline(in, line)) {
			n++;
			auto p = line.find("// @seccion ");
			if (p != std::string::npos) {
				Section s;
				s.file = f; s.line = n;
				std::string rest = line.substr(p + 12);
				auto bar = rest.find('|');
				s.id = rest.substr(0, bar);
				s.title = bar == std::string::npos ? rest : rest.substr(bar + 1);
				while (!s.title.empty() && s.title[0] == ' ') s.title.erase(0, 1);
				while (!s.id.empty() && s.id.back() == ' ') s.id.pop_back();
				out.push_back(s);
				cur = &out.back();
				continue;
			}
			auto q = line.find("// @explica ");
			if (q != std::string::npos && cur) {
				if (!cur->explain.empty()) cur->explain += " ";
				cur->explain += line.substr(q + 12);
				continue;
			}
			cur = nullptr;
		}
	}
	return out;
}

std::string readLines(std::filesystem::path const& f, int from, int count) {
	std::ifstream in(f);
	std::string line, out;
	int n = 0;
	while (std::getline(in, line)) {
		n++;
		if (n < from) continue;
		if (n >= from + count) break;
		std::string l2;
		for (char ch : line) { if (ch == '\t') l2 += "    "; else if (ch != '\r') l2 += ch; }
		out += fmt::format("{:>5}  {}\n", n, l2);
	}
	return out;
}

#ifdef GEODE_IS_WINDOWS
std::wstring widen(std::string const& s) {
	if (s.empty()) return {};
	int n = MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), nullptr, 0);
	std::wstring w(n, L'\0');
	MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), w.data(), n);
	return w;
}
std::string regRead(HKEY root, const wchar_t* sub, const wchar_t* name) {
	HKEY k;
	if (RegOpenKeyExW(root, sub, 0, KEY_READ, &k) != ERROR_SUCCESS) return {};
	std::vector<wchar_t> buf(32768, L'\0'), ex(32768, L'\0');
	DWORD sz = static_cast<DWORD>((buf.size() - 1) * sizeof(wchar_t)); DWORD type = 0;
	std::string out;
	if (RegQueryValueExW(k, name, nullptr, &type, reinterpret_cast<LPBYTE>(buf.data()), &sz) == ERROR_SUCCESS && (type == REG_SZ || type == REG_EXPAND_SZ)) {
		DWORD n = ExpandEnvironmentStringsW(buf.data(), ex.data(), 32767);
		std::wstring w = (n > 0 && n < 32767) ? std::wstring(ex.data()) : std::wstring(buf.data());
		int m = WideCharToMultiByte(CP_UTF8, 0, w.c_str(), -1, nullptr, 0, nullptr, nullptr);
		out.resize(m > 0 ? m - 1 : 0);
		if (m > 1) WideCharToMultiByte(CP_UTF8, 0, w.c_str(), -1, out.data(), m, nullptr, nullptr);
	}
	RegCloseKey(k);
	return out;
}
// Lo que instalaste con el juego abierto no lo ve el juego hasta reiniciarlo: se lee del registro.
void refreshEnv() {
	std::string mach = regRead(HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Control\\Session Manager\\Environment", L"Path");
	std::string user = regRead(HKEY_CURRENT_USER, L"Environment", L"Path");
	if (!mach.empty() || !user.empty()) SetEnvironmentVariableW(L"PATH", widen(mach + ";" + user).c_str());
	std::string sdk = regRead(HKEY_CURRENT_USER, L"Environment", L"GEODE_SDK");
	if (sdk.empty()) sdk = regRead(HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Control\\Session Manager\\Environment", L"GEODE_SDK");
	if (!sdk.empty()) SetEnvironmentVariableW(L"GEODE_SDK", widen(sdk).c_str());
}
bool inPath(const wchar_t* exe) {
	wchar_t buf[MAX_PATH];
	return SearchPathW(nullptr, exe, nullptr, MAX_PATH, buf, nullptr) > 0;
}
std::string envStr(const char* n) {
	std::vector<wchar_t> buf(32768, L'\0');
	DWORD r = GetEnvironmentVariableW(widen(n).c_str(), buf.data(), 32768);
	if (r == 0 || r >= 32768) return {};
	int m = WideCharToMultiByte(CP_UTF8, 0, buf.data(), -1, nullptr, 0, nullptr, nullptr);
	std::string out(m > 0 ? m - 1 : 0, '\0');
	if (m > 1) WideCharToMultiByte(CP_UTF8, 0, buf.data(), -1, out.data(), m, nullptr, nullptr);
	return out;
}
#else
void refreshEnv() {}
std::string envStr(const char* n) { auto v = std::getenv(n); return v ? v : ""; }
#endif

struct Tools {
	bool vs = false, clang = false, cmake = false, cli = false, sdk = false;
	std::string vsDir, cmakeDir, sdkVer;
};

Tools checkTools() {
	Tools t;
	refreshEnv();
	std::error_code ec;
	std::vector<std::filesystem::path> roots;
	for (auto n : {"ProgramFiles", "ProgramFiles(x86)"}) {
		auto v = envStr(n);
		if (!v.empty()) roots.push_back(std::filesystem::path(v) / "Microsoft Visual Studio");
	}
	for (auto& r : roots) {
		for (auto& ver : std::filesystem::directory_iterator(r, ec)) {
			for (auto& ed : std::filesystem::directory_iterator(ver.path(), ec)) {
				if (std::filesystem::exists(ed.path() / "VC" / "Tools" / "MSVC", ec)) {
					t.vs = true;
					if (t.vsDir.empty() || std::filesystem::exists(ed.path() / "VC" / "Tools" / "Llvm" / "x64" / "bin" / "clang-cl.exe", ec))
						t.vsDir = fpp::pathStr(ed.path());
				}
			}
		}
	}
	if (!t.vsDir.empty()) {
		std::filesystem::path vd = t.vsDir;
		t.clang = std::filesystem::exists(vd / "VC" / "Tools" / "Llvm" / "x64" / "bin" / "clang-cl.exe", ec);
		auto cm = vd / "Common7" / "IDE" / "CommonExtensions" / "Microsoft" / "CMake" / "CMake" / "bin";
		if (std::filesystem::exists(cm / "cmake.exe", ec)) { t.cmake = true; t.cmakeDir = fpp::pathStr(cm); }
	}
#ifdef GEODE_IS_WINDOWS
	if (inPath(L"cmake.exe")) t.cmake = true;
	t.cli = inPath(L"geode.exe");
#endif
	auto sdk = envStr("GEODE_SDK");
	if (!sdk.empty()) {
		std::ifstream v(std::filesystem::path(sdk) / "VERSION");
		std::string s; std::getline(v, s);
		while (!s.empty() && (s.back() == '\r' || s.back() == ' ' || s.back() == '\n')) s.pop_back();
		t.sdkVer = s;
		t.sdk = !s.empty();
	}
	return t;
}

// Explicacion sencilla de un error del compilador.
std::string explainError(std::string const& msg) {
	struct P { const char* k; const char* es; };
	static const P pats[] = {
		{"expected ';'", "falta un ';' (punto y coma) al final de la linea, o en la anterior"},
		{"C2143", "falta un ';' (punto y coma) o un parentesis/llave"},
		{"expected '}'", "falta cerrar una llave '}'"},
		{"C1075", "una llave '{' no tiene su '}' de cierre"},
		{"expected ')'", "falta cerrar un parentesis ')'"},
		{"use of undeclared identifier", "usas un nombre que no existe (puede estar mal escrito)"},
		{"C2065", "usas un nombre que no existe (puede estar mal escrito)"},
		{"C3861", "esa funcion no existe (puede estar mal escrita)"},
		{"no member named", "ese campo o funcion no existe en ese objeto"},
		{"C2039", "ese campo o funcion no existe en ese objeto"},
		{"cannot initialize", "el tipo de dato no coincide (por ejemplo texto donde va un numero)"},
		{"C2440", "el tipo de dato no coincide (por ejemplo texto donde va un numero)"},
		{"redefinition", "ese nombre ya estaba definido antes (esta repetido)"},
		{"C2084", "esa funcion ya estaba definida (esta repetida)"},
		{"expected expression", "falta algo en la expresion (un numero o nombre)"},
		{"C2059", "hay algo mal escrito en esa linea"},
		{"too few arguments", "a la funcion le faltan datos (argumentos)"},
		{"too many arguments", "a la funcion le sobran datos (argumentos)"},
	};
	for (auto& p : pats) if (msg.find(p.k) != std::string::npos) return p.es;
	return "error del compilador";
}

struct Compile {
	std::atomic<int> state{0}; // 0 nada, 1 compilando, 2 listo, 3 fallo
	std::mutex mx;
	std::string log, phase, result, errFile, errMsg, errEs;
	int errLine = 0;
	std::chrono::steady_clock::time_point t0;
};
Compile g_comp;

void compileThread(Tools tools) {
	auto setPhase = [](std::string p) { std::lock_guard l(g_comp.mx); g_comp.phase = std::move(p); };
	auto finish = [](int st, std::string res) { { std::lock_guard l(g_comp.mx); g_comp.result = std::move(res); } g_comp.state = st; };
	const auto src = srcDir();
	std::string out;
#ifdef GEODE_IS_WINDOWS
	if (!tools.cmakeDir.empty()) SetEnvironmentVariableW(L"FP_CMAKE_DIR", widen(tools.cmakeDir).c_str());
	SECURITY_ATTRIBUTES sa{sizeof(sa), nullptr, TRUE};
	HANDLE rd = nullptr, wr = nullptr;
	if (!CreatePipe(&rd, &wr, &sa, 0)) { finish(3, "No se pudo empezar a compilar (tuberia)."); return; }
	SetHandleInformation(rd, HANDLE_FLAG_INHERIT, 0);
	STARTUPINFOW si{}; si.cb = sizeof(si);
	si.dwFlags = STARTF_USESTDHANDLES | STARTF_USESHOWWINDOW; si.wShowWindow = SW_HIDE;
	si.hStdOutput = wr; si.hStdError = wr; si.hStdInput = nullptr;
	PROCESS_INFORMATION pi{};
	std::wstring cmd = L"cmd.exe /c \"\"" + (src / "compilar.bat").wstring() + L"\"\"";
	std::wstring cwd = src.wstring();
	if (!CreateProcessW(nullptr, cmd.data(), nullptr, nullptr, TRUE, CREATE_NO_WINDOW, nullptr, cwd.c_str(), &si, &pi)) {
		CloseHandle(rd); CloseHandle(wr);
		finish(3, "No se pudo abrir compilar.bat. Revisa que exista en la carpeta del codigo.");
		return;
	}
	CloseHandle(wr);
	char buf[4096]; DWORD n = 0;
	std::string lineBuf;
	while (ReadFile(rd, buf, sizeof(buf), &n, nullptr) && n > 0) {
		std::string chunk(buf, n);
		out += chunk;
		lineBuf += chunk;
		size_t p;
		while ((p = lineBuf.find('\n')) != std::string::npos) {
			std::string ln = lineBuf.substr(0, p);
			lineBuf.erase(0, p + 1);
			if (!ln.empty() && ln.back() == '\r') ln.pop_back();
			if (ln.rfind("[", 0) == 0 && ln.size() > 4 && ln[2] == '/') setPhase(ln);
			{ std::lock_guard l(g_comp.mx); g_comp.log += ln + "\n"; }
		}
	}
	CloseHandle(rd);
	WaitForSingleObject(pi.hProcess, INFINITE);
	DWORD code = 1;
	GetExitCodeProcess(pi.hProcess, &code);
	CloseHandle(pi.hProcess); CloseHandle(pi.hThread);
#else
	DWORD code = 1;
	(void)tools;
#endif
	{ std::ofstream f(src / "compilar-registro.txt"); f << out; }
	if (code != 0) {
		// primer error del compilador
		std::regex re(R"(([A-Za-z]:[^\(\r\n]*|[^\s\(]+)\((\d+)(?:,\d+)?\)\s*:\s*(?:fatal\s+)?error\s*([A-Z]*\d*)?\s*:?\s*(.*))");
		std::istringstream in(out);
		std::string ln;
		while (std::getline(in, ln)) {
			std::smatch m;
			if (std::regex_search(ln, m, re)) {
				std::lock_guard l(g_comp.mx);
				g_comp.errFile = m[1].str();
				g_comp.errLine = std::atoi(m[2].str().c_str());
				g_comp.errMsg = m[3].str() + " " + m[4].str();
				g_comp.errEs = explainError(g_comp.errMsg);
				break;
			}
		}
		std::string res;
		if (out.find("FALLO_PREPARAR") != std::string::npos) {
			res = "No se pudo preparar el proyecto. Suele ser que falta algo por instalar (mira la guia) o que la version del SDK no coincide.";
			if (out.find("ClangCL") != std::string::npos || out.find("toolset") != std::string::npos)
				res = "Falta \"Herramientas de Clang de C++ para Windows\" en el instalador de Visual Studio (mira la guia).";
		} else if (!g_comp.errFile.empty()) {
			res = fmt::format("Error en {} linea {}: {}.", fpp::pathStr(std::filesystem::path(g_comp.errFile).filename()), g_comp.errLine, g_comp.errEs);
		} else {
			res = "No compilo. Abre el registro para ver el detalle.";
		}
		finish(3, res);
		return;
	}
	setPhase("Instalando...");
	std::error_code ec;
	std::filesystem::path built;
	for (auto& e : std::filesystem::recursive_directory_iterator(src / "build", ec)) {
		if (e.path().filename() == "kuang.fp-counter.geode") { built = e.path(); break; }
	}
	if (built.empty()) { finish(3, "Compilo, pero no encontre el archivo .geode en la carpeta build."); return; }
	const auto installed = fpp::pkgPath();
	std::filesystem::create_directories(backupDir(), ec);
	{
		auto now = std::chrono::system_clock::to_time_t(std::chrono::system_clock::now());
		std::tm tm{};
#ifdef GEODE_IS_WINDOWS
		localtime_s(&tm, &now);
#else
		localtime_r(&now, &tm);
#endif
		char nm[64];
		std::strftime(nm, sizeof(nm), "fp-%Y%m%d-%H%M%S.geode", &tm);
		std::filesystem::copy_file(installed, backupDir() / nm, std::filesystem::copy_options::overwrite_existing, ec);
	}
	std::filesystem::copy_file(built, installed, std::filesystem::copy_options::overwrite_existing, ec);
	if (ec) { finish(3, "Compilo, pero no se pudo reemplazar el mod: " + ec.message()); return; }
	finish(2, "Listo. Reinicia el juego para usar la version nueva. (La anterior quedo guardada.)");
}

void startCompile() {
	if (g_comp.state == 1) return;
	Tools t = checkTools();
	{
		std::lock_guard l(g_comp.mx);
		g_comp.log.clear(); g_comp.phase = "Empezando..."; g_comp.result.clear();
		g_comp.errFile.clear(); g_comp.errMsg.clear(); g_comp.errEs.clear(); g_comp.errLine = 0;
		g_comp.t0 = std::chrono::steady_clock::now();
	}
	g_comp.state = 1;
	std::thread(compileThread, t).detach();
}

void openInEditor(std::filesystem::path const& file, int line) {
#ifdef GEODE_IS_WINDOWS
	refreshEnv();
	std::error_code ec;
	std::vector<std::filesystem::path> code;
	auto la = envStr("LOCALAPPDATA"), pf = envStr("ProgramFiles");
	if (!la.empty()) code.push_back(std::filesystem::path(la) / "Programs" / "Microsoft VS Code" / "Code.exe");
	if (!pf.empty()) code.push_back(std::filesystem::path(pf) / "Microsoft VS Code" / "Code.exe");
	for (auto& c : code) {
		if (std::filesystem::exists(c, ec)) {
			std::wstring args = L"-g \"" + file.wstring() + L":" + std::to_wstring(std::max(1, line)) + L"\"";
			ShellExecuteW(nullptr, L"open", c.wstring().c_str(), args.c_str(), nullptr, SW_SHOWNORMAL);
			return;
		}
	}
	std::vector<std::filesystem::path> npp;
	if (!pf.empty()) npp.push_back(std::filesystem::path(pf) / "Notepad++" / "notepad++.exe");
	auto pf86 = envStr("ProgramFiles(x86)");
	if (!pf86.empty()) npp.push_back(std::filesystem::path(pf86) / "Notepad++" / "notepad++.exe");
	for (auto& c : npp) {
		if (std::filesystem::exists(c, ec)) {
			std::wstring args = L"-n" + std::to_wstring(std::max(1, line)) + L" \"" + file.wstring() + L"\"";
			ShellExecuteW(nullptr, L"open", c.wstring().c_str(), args.c_str(), nullptr, SW_SHOWNORMAL);
			return;
		}
	}
	std::wstring args = L"\"" + file.wstring() + L"\"";
	ShellExecuteW(nullptr, L"open", L"notepad.exe", args.c_str(), nullptr, SW_SHOWNORMAL);
	note(fmt::format("Abierto en el Bloc de notas: busca la linea {} (Ctrl+G)", line));
#else
	(void)file; (void)line;
#endif
}

const char* kGuide = R"(# Instalar lo necesario para compilar

Solo hace falta **una vez**. Son unos 8-10 GB. Cuando termines, vuelve a la pestana **Codigo** y pulsa **Revisar**.

## 1. Visual Studio Build Tools 2022
Descargalo aqui: [Visual Studio Build Tools](https://visualstudio.microsoft.com/visual-cpp-build-tools/)

En el instalador marca **"Desarrollo para el escritorio con C++"**. A la derecha, en *Detalles de la instalacion*, marca tambien:
- **"Herramientas de CMake de C++ para Windows"**
- **"Herramientas de Clang de C++ para Windows"**

Pulsa *Instalar* y espera.

## 2. Geode CLI
Descargalo aqui: [Geode CLI (releases)](https://github.com/geode-sdk/cli/releases/latest)

Baja el archivo que termina en **win.zip**, descomprimelo en una carpeta fija (por ejemplo `C:\geode-cli`) y agrega esa carpeta al **PATH**:
*Inicio > "Editar las variables de entorno del sistema" > Variables de entorno > Path > Nuevo > C:\geode-cli*

## 3. SDK de Geode (version 5.10.1)
Abre **Simbolo del sistema** (cmd) y escribe, uno por uno:

`geode sdk install`

`geode sdk update v5.10.1`

`geode sdk install-binaries`

El primero crea la variable **GEODE_SDK** sola.

## 4. Listo
Vuelve al juego, pestana **Codigo**, pulsa **Revisar**: todo debe salir en **SI**. Despues ya puedes usar **Compilar y actualizar**.

*La primera compilacion tarda mas (5-10 minutos, descarga cosas). Las siguientes, 1-3 minutos.*
)";

// ------------------------------------------------------------------------------------------
// Modo mover: arrastrar el contador, el rango, el porcentaje y el circulo con el mouse
// ------------------------------------------------------------------------------------------
class MoveLayer : public CCLayer {
	int m_drag = -1;
	CCPoint m_last;
	CCDrawNode* m_draw = nullptr;
	CCLabelBMFont* m_hint = nullptr;
	std::function<void()> m_done;
	CCRect rectOf(int k, CCPoint& labelPos, std::string& name) {
		const Tun& t = tun::base();
		auto win = CCDirector::sharedDirector()->getWinSize();
		const float sc = t.cntEscala / 0.42f;
		switch (k) {
			case 0: { name = "Contador"; float top = win.height - t.cntArriba + 8.f; float h = t.cntFila * 12.f; labelPos = CCPoint(t.cntX, top + 6.f); return CCRect(t.cntX - 3.f, top - h, 90.f * sc, h); }
			case 1: { name = "Rango"; float w = 220.f * (t.notaEscala / 0.45f), h = 16.f * (t.notaEscala / 0.45f); float x = win.width - t.notaDer - w, y = win.height - t.notaArriba - h / 2.f; labelPos = CCPoint(x, y + h + 6.f); return CCRect(x, y, w, h); }
			case 2: { name = "Porcentaje"; float s2 = t.pctEscala / 0.42f; float y = t.pctY - 17.f * s2 - 8.f; labelPos = CCPoint(t.pctX, t.pctY + 14.f); return CCRect(t.pctX - 3.f, y, 80.f * s2, 17.f * s2 + 16.f); }
			case 3: {
				name = "Circulo";
				CCPoint c = circleScreen();
				float r = std::max(10.f, t.ringRadio * worldScale());
				labelPos = CCPoint(c.x - r, c.y + r + 6.f);
				return CCRect(c.x - r - 30.f, c.y - r, 2 * r + 30.f, 2 * r);
			}
		}
		return {};
	}
	float worldScale() {
		auto pl = PlayLayer::get();
		if (!pl || !pl->m_objectLayer) return 1.f;
		auto a = pl->m_objectLayer->convertToWorldSpace({0.f, 0.f});
		auto b = pl->m_objectLayer->convertToWorldSpace({100.f, 0.f});
		return std::max(0.05f, (b.x - a.x) / 100.f);
	}
	CCPoint playerScreen() {
		auto pl = PlayLayer::get();
		if (!pl || !pl->m_player1 || !pl->m_objectLayer) { auto w = CCDirector::sharedDirector()->getWinSize(); return {w.width / 2.f, w.height / 2.f}; }
		return pl->m_objectLayer->convertToWorldSpace(pl->m_player1->getPosition());
	}
	CCPoint circleScreen() {
		const Tun& t = tun::base();
		return playerScreen() + CCPoint(t.ringOffX, t.ringOffY) * worldScale();
	}
	void redraw() {
		m_draw->clear();
		m_draw->removeAllChildren();
		const Tun& t = tun::base();
		for (int k = 0; k < 4; k++) {
			CCPoint lp; std::string nm;
			CCRect r = rectOf(k, lp, nm);
			ccColor3B col = k == 0 ? kBlue : k == 1 ? kOrange : k == 2 ? kGreen : ccColor3B{200, 90, 220};
			rectDraw(m_draw, r.origin.x, r.origin.y, r.size.width, r.size.height, c4(col, m_drag == k ? 0.25f : 0.12f), 1.f, c4(col));
			auto l = label(nm, "bigFont.fnt", 0.3f, col, {0.f, 0.5f});
			l->setPosition(lp);
			m_draw->addChild(l);
		}
		// circulo de ejemplo junto al jugador
		CCPoint c = circleScreen();
		float ws = worldScale();
		m_draw->drawCircle(c, t.ringRadio * ws, {0, 0, 0, 0}, t.ringGrosor * ws, c4(t.bucketCol[2]), 32);
		auto l = label("2.5", "bigFont.fnt", t.ringTexto * ws, t.bucketCol[2], {1.f, 0.5f});
		l->setPosition(c + CCPoint(t.ringTextoX, t.ringTextoY) * ws);
		m_draw->addChild(l);
		CCPoint p = playerScreen();
		m_draw->drawDot(p, 2.f, {1.f, 1.f, 1.f, 0.8f});
	}
	bool init(std::function<void()> done) {
		if (!CCLayer::init()) return false;
		m_done = std::move(done);
		auto win = CCDirector::sharedDirector()->getWinSize();
		auto shade = CCLayerColor::create({0, 0, 0, 60});
		this->addChild(shade, -1);
		m_draw = CCDrawNode::create();
		this->addChild(m_draw);
		m_hint = label("Arrastra los cuadros con el mouse. Pulsa Listo al terminar.", "bigFont.fnt", 0.3f, kWhite, {0.5f, 0.5f});
		m_hint->setPosition({win.width / 2.f, 46.f});
		this->addChild(m_hint);
		auto menu = CCMenu::create();
		menu->setPosition({0.f, 0.f});
		menu->setTouchPriority(-610);
		auto ok = flatBtn("Listo", kGreen, 90.f, [this] { this->finish(); }, 22.f, 0.4f);
		ok->setPosition({win.width / 2.f, 22.f});
		menu->addChild(ok);
		this->addChild(menu, 5);
		fpMoveSample(true);
		redraw();
		return true;
	}
	void finish() {
		fpMoveSample(false);
		tun::changed();
		auto done = m_done;
		this->removeFromParent();
		if (done) done();
	}
public:
	static MoveLayer* create(std::function<void()> done) {
		auto r = new MoveLayer();
		if (r->init(std::move(done))) { r->autorelease(); return r; }
		delete r;
		return nullptr;
	}
	void onEnter() override {
		CCLayer::onEnter();
		CCTouchDispatcher::get()->addTargetedDelegate(this, -600, true);
	}
	void onExit() override {
		CCTouchDispatcher::get()->removeDelegate(this);
		CCLayer::onExit();
	}
	bool ccTouchBegan(CCTouch* t, CCEvent*) override {
		CCPoint p = t->getLocation();
		m_drag = -1;
		for (int k = 3; k >= 0; k--) {
			CCPoint lp; std::string nm;
			if (rectOf(k, lp, nm).containsPoint(p)) { m_drag = k; break; }
		}
		m_last = p;
		redraw();
		return true;
	}
	void ccTouchMoved(CCTouch* t, CCEvent*) override {
		if (m_drag < 0) return;
		CCPoint p = t->getLocation();
		CCPoint d = p - m_last;
		m_last = p;
		Tun& b = tun::base();
		switch (m_drag) {
			case 0: b.cntX += d.x; b.cntArriba -= d.y; break;
			case 1: b.notaDer -= d.x; b.notaArriba -= d.y; break;
			case 2: b.pctX += d.x; b.pctY += d.y; break;
			case 3: { float ws = worldScale(); b.ringOffX += d.x / ws; b.ringOffY += d.y / ws; break; }
		}
		tun::touch();
		redraw();
	}
	void ccTouchEnded(CCTouch*, CCEvent*) override { m_drag = -1; redraw(); }
	void ccTouchCancelled(CCTouch*, CCEvent*) override { m_drag = -1; redraw(); }
};

// ------------------------------------------------------------------------------------------
// La ventana principal del editor
// ------------------------------------------------------------------------------------------
enum DefKind { K_SLIDER, K_TOGGLE, K_COLOR4, K_BUCKETS, K_INFO };
struct Def {
	int kind = K_SLIDER;
	std::string name, help;
	float* f = nullptr;
	bool* b = nullptr;
	ccColor4F* c = nullptr;
	float lo = 0.f, hi = 1.f, step = 0.01f;
	int prec = 2;
	bool measure = false; // cambia la medicion
};

class EditorPopup : public geode::Popup {
	static constexpr float W = 500.f, H = 300.f;
	int m_tab = 0, m_page = 0;
	CCMenu* m_menu = nullptr;     // pestanas y barra de abajo (fijos)
	CCNode* m_dyn = nullptr;      // contenido de la pestana
	CCMenu* m_dynMenu = nullptr;
	CCDrawNode* m_prev = nullptr;
	std::vector<Def> m_defs;
	std::vector<CCMenuItemSpriteExtra*> m_tabBtns;
	CCLabelBMFont* m_pageLbl = nullptr;
	CCNode* m_bottom = nullptr;
	// pestana codigo
	CCLabelBMFont* m_compPhase = nullptr;
	SimpleTextArea* m_compRes = nullptr;
	CCMenuItemSpriteExtra* m_goErr = nullptr;
	int m_lastCompState = -1;
	std::vector<Section> m_sections;
	Tools m_tools;
	bool m_toolsChecked = false;

	static constexpr int kRows = 6;
	static constexpr int kTabs = 8;
	static constexpr const char* kTabNames[kTabs] = {"Trayectoria", "Circulos", "Pantalla", "Medicion", "Frame perfect", "Comparar", "Reglas", "Codigo"};
	int m_fpVeh = 4, m_fpSize = -1; // pestana Frame perfect: vehiculo y tamano (-1 ambos)

	bool init() {
		if (!Popup::init(W, H, "square02_small.png")) return false;
		if (m_bgSprite) m_bgSprite->setOpacity(245);
		if (auto x = ButtonSprite::create("X", "bigFont.fnt", "GJ_button_04.png")) this->setCloseButtonSpr(x, 0.6f);
		this->setTitle("Editor del FP Counter", "bigFont.fnt", 0.45f, 14.f);
		m_menu = CCMenu::create();
		m_menu->setPosition({0.f, 0.f});
		m_mainLayer->addChild(m_menu, 5);
		// pestanas
		const float tw = (W - 30.f) / kTabs;
		for (int i = 0; i < kTabs; i++) {
			auto b = flatBtn(kTabNames[i], i == m_tab ? kBlue : kDark, tw - 4.f, [this, i] { m_tab = i; m_page = 0; this->rebuild(); }, 18.f, 0.3f);
			b->setPosition({15.f + tw * i + tw / 2.f, H - 38.f});
			m_menu->addChild(b);
			m_tabBtns.push_back(b);
		}
		m_dyn = CCNode::create();
		m_mainLayer->addChild(m_dyn, 2);
		this->schedule(schedule_selector(EditorPopup::tick), 0.25f);
		this->rebuildNow();
		return true;
	}

	void tick(float) {
		if (m_tab != 7) return;
		int st = g_comp.state.load();
		if (!m_compPhase) return;
		if (st == 1) {
			auto secs = std::chrono::duration_cast<std::chrono::seconds>(std::chrono::steady_clock::now() - g_comp.t0).count();
			std::string ph;
			{ std::lock_guard l(g_comp.mx); ph = g_comp.phase; }
			m_compPhase->setString(fmt::format("Compilando... {}:{:02}  {}", secs / 60, secs % 60, ph).c_str());
			m_compPhase->setColor({255, 220, 90});
		}
		if (st != m_lastCompState) {
			m_lastCompState = st;
			if (st >= 2) this->rebuild();
		}
	}

	void clearDyn() {
		m_dyn->removeAllChildren();
		m_dynMenu = CCMenu::create();
		m_dynMenu->setPosition({0.f, 0.f});
		m_dyn->addChild(m_dynMenu, 5);
		m_prev = nullptr;
		m_pageLbl = nullptr;
		m_compPhase = nullptr; m_compRes = nullptr; m_goErr = nullptr;
	}

	void updateTabs() {
		const float tw = (W - 30.f) / kTabs;
		for (int i = 0; i < kTabs; i++) {
			auto b = m_tabBtns[i];
			b->setNormalImage(flatSprite(kTabNames[i], i == m_tab ? kBlue : kDark, tw - 4.f, 18.f, 0.3f));
		}
	}

	// barra de abajo: restaurar, perfiles, mover y paginas
	void bottomBar(int pages) {
		auto rest = flatBtn("Restaurar v0.42.14", kRed, 118.f, [this] {
			geode::createQuickPopup("Restaurar", "Todos los ajustes y reglas vuelven a los de la <cg>v0.42.14</c> (la version que media bien). Tus perfiles guardados no se borran.", "Cancelar", "Restaurar", [this](FLAlertLayer*, bool yes) {
				if (!yes) return;
				tun::resetFactory();
				this->rebuild();
				note("Ajustes de fabrica (v0.42.14)", NotificationIcon::Success);
			});
		}, 20.f, 0.3f);
		rest->setPosition({78.f, 20.f});
		m_dynMenu->addChild(rest);
		auto prof = flatBtn("Perfiles", kDark, 70.f, [this] { this->openProfiles(); }, 20.f, 0.3f);
		prof->setPosition({180.f, 20.f});
		m_dynMenu->addChild(prof);
		auto mv = flatBtn("Mover con el mouse", kDark, 112.f, [this] { this->startMove(); }, 20.f, 0.3f);
		mv->setPosition({278.f, 20.f});
		m_dynMenu->addChild(mv);
		pagerAt(pages, 20.f);
	}

	void pagerAt(int pages, float y) {
		if (pages <= 1) return;
		auto l = flatBtn("<", kDark, 22.f, [this] { if (m_page > 0) { m_page--; this->rebuild(); } }, 20.f, 0.4f);
		l->setPosition({W - 82.f, y});
		m_dynMenu->addChild(l);
		auto r = flatBtn(">", kDark, 22.f, [this, pages] { if (m_page < pages - 1) { m_page++; this->rebuild(); } }, 20.f, 0.4f);
		r->setPosition({W - 22.f, y});
		m_dynMenu->addChild(r);
		m_pageLbl = label(fmt::format("{}/{}", m_page + 1, pages), "bigFont.fnt", 0.32f, kWhite, {0.5f, 0.5f});
		m_pageLbl->setPosition({W - 52.f, y});
		m_dyn->addChild(m_pageLbl);
	}

	Rule* factoryRule(const char* title) {
		for (auto& r : tun::rules()) if (r.fabrica && r.titulo == title) return &r;
		return nullptr;
	}

	std::vector<Def> defsFor(int tab) {
		Tun& t = tun::base();
		std::vector<Def> v;
		auto S = [&](std::string n, std::string h, float* f, float lo, float hi, float step, int prec, bool meas = false) {
			Def d; d.kind = K_SLIDER; d.name = n; d.help = h; d.f = f; d.lo = lo; d.hi = hi; d.step = step; d.prec = prec; d.measure = meas; v.push_back(d);
		};
		auto T = [&](std::string n, std::string h, bool* b, bool meas = false) { Def d; d.kind = K_TOGGLE; d.name = n; d.help = h; d.b = b; d.measure = meas; v.push_back(d); };
		auto C = [&](std::string n, std::string h, ccColor4F* c) { Def d; d.kind = K_COLOR4; d.name = n; d.help = h; d.c = c; v.push_back(d); };
		switch (tab) {
			case 0:
				C("Color al mantener", "Camino si mantienes o haces click ahora.", &t.colMant);
				C("Color al soltar", "Camino si sueltas ahora.", &t.colSolt);
				S("Grosor de la linea", "Que tan gruesa se dibuja la trayectoria.", &t.trajGrosor, 0.1f, 4.f, 0.05f, 2);
				S("Largo (segundos)", "Cuanto camino se dibuja hacia adelante.", &t.trajSeg, 0.1f, 5.f, 0.05f, 2);
				S("Transparencia", "1 = solida, 0 = invisible.", &t.trajOpac, 0.f, 1.f, 0.05f, 2);
				T("Cajas de choque", "Dibujar la caja roja y azul donde moririas.", &t.trajCajas);
				S("Tamano de la caja", "Solo el dibujo de la caja (no cambia lo que mide).", &t.cajaEscala, 0.1f, 3.f, 0.05f, 2);
				S("Grosor de la caja", "Borde de la caja roja (la azul va a la mitad).", &t.cajaGrosor, 0.1f, 4.f, 0.05f, 2);
				C("Color de la caja", "Caja donde moririas.", &t.colCaja);
				C("Color caja interior", "La caja pequena de dentro.", &t.colInterior);
				S("Tamano caja interior", "Fraccion de la caja roja (de fabrica 0.15).", &t.interiorFrac, 0.f, 1.f, 0.01f, 2);
				T("Camino contrario", "Desde donde choca, dibujar tambien el camino con el boton al reves.", &t.trajAlt);
				T("Marcas de frames", "Puntitos sobre el camino cada X frames, para contar como en Mega Hack (blanco = cada 5).", &t.trajMarcas);
				S("Marca cada (frames)", "Cada cuantos frames va un puntito (0.1 = cada decima con CBF).", &t.trajMarcaCada, 0.1f, 10.f, 0.1f, 1);
				T("Frame donde pierde", "Escribe sobre la caja roja en cuantos frames (desde ahora) choca cada camino.", &t.trajFrameMuerte);
				S("Mover a los lados", "Mueve todo el dibujo a la izquierda o derecha.", &t.trajOffX, -60.f, 60.f, 0.5f, 1);
				S("Mover arriba/abajo", "Mueve todo el dibujo hacia arriba o abajo.", &t.trajOffY, -60.f, 60.f, 0.5f, 1);
				break;
			case 1: {
				Def d; d.kind = K_BUCKETS; d.name = "Colores por rango"; d.help = "Toca un color para cambiarlo (de 0-1 frames a 10+)."; v.push_back(d);
				S("Tamano del circulo", "Radio del circulo de cada click.", &t.ringRadio, 2.f, 30.f, 0.5f, 1);
				S("Grosor del circulo", "Borde del circulo.", &t.ringGrosor, 0.2f, 5.f, 0.1f, 1);
				S("Tamano del numero", "El numero de frames junto al circulo.", &t.ringTexto, 0.1f, 1.f, 0.01f, 2);
				S("Numero: lado", "Posicion del numero respecto al circulo (izquierda/derecha).", &t.ringTextoX, -60.f, 60.f, 0.5f, 1);
				S("Numero: altura", "Posicion del numero respecto al circulo (arriba/abajo).", &t.ringTextoY, -40.f, 40.f, 0.5f, 1);
				S("Circulo: lado", "Mueve el circulo respecto al jugador.", &t.ringOffX, -80.f, 80.f, 0.5f, 1);
				S("Circulo: altura", "Mueve el circulo respecto al jugador.", &t.ringOffY, -80.f, 80.f, 0.5f, 1);
				break;
			}
			case 2:
				S("Contador: lado", "Distancia desde el borde izquierdo.", &t.cntX, 0.f, 400.f, 1.f, 0);
				S("Contador: altura", "Distancia desde arriba.", &t.cntArriba, 0.f, 300.f, 1.f, 0);
				S("Contador: tamano", "Tamano de las letras del contador.", &t.cntEscala, 0.1f, 1.f, 0.01f, 2);
				S("Contador: espacio", "Espacio entre filas.", &t.cntFila, 4.f, 40.f, 0.5f, 1);
				S("Rango: lado", "Texto \"Puede ser FP de 1 a 3\": distancia al borde derecho.", &t.notaDer, 0.f, 500.f, 1.f, 0);
				S("Rango: altura", "Distancia desde arriba.", &t.notaArriba, 0.f, 300.f, 1.f, 0);
				S("Rango: tamano", "Tamano de ese texto.", &t.notaEscala, 0.1f, 1.f, 0.01f, 2);
				S("Porcentaje: lado", "Porcentaje y precision de abajo a la izquierda.", &t.pctX, 0.f, 500.f, 1.f, 0);
				S("Porcentaje: altura", "Distancia desde abajo.", &t.pctY, 0.f, 300.f, 1.f, 0);
				S("Porcentaje: tamano", "Tamano de esos textos.", &t.pctEscala, 0.1f, 1.f, 0.01f, 2);
				break;
			case 3: {
				if (Rule* r = factoryRule("Rescate del wave")) {
					T("Rescate del wave", "Un choque que tu siguiente click evita (dandolo un poco antes) no cuenta.", &r->on, true);
					for (auto& a : r->acts) if (a.par == RP_RESCATE_FR) S("Margen del rescate", "Cuantos frames se puede adelantar tu siguiente click (fabrica 10).", &a.num, 1.f, 30.f, 1.f, 0, true);
				}
				if (Rule* r = factoryRule("Sumar islitas")) T("Sumar islitas", "Tramos separados por 1 frame que no pasa se suman.", &r->on, true);
				static const char* veh[8] = {"cubo", "nave", "ufo", "bola", "wave", "robot", "arana", "swing"};
				for (int k = 0; k < 8; k++)
					S(fmt::format("Hitbox al medir: {}", veh[k]), "1 = la del juego. Menos = mas chica, mas = mas grande.", &t.hitMul[k], 0.2f, 2.f, 0.05f, 2, true);
				break;
			}
		}
		return v;
	}

	// Reconstruir la pestana en el siguiente frame: si se hace dentro del toque de un boton, ese boton se
	// borraria mientras el juego todavia lo esta usando (y se cerraria el juego).
	bool m_rebuildQueued = false;
	void rebuild() {
		if (m_rebuildQueued) return;
		m_rebuildQueued = true;
		Ref<EditorPopup> self = this;
		Loader::get()->queueInMainThread([self] {
			self->m_rebuildQueued = false;
			if (self->getParent()) self->rebuildNow();
		});
	}
	void rebuildNow() {
		clearDyn();
		updateTabs();
		if (m_tab <= 3) buildSettings();
		else if (m_tab == 4) buildFP();
		else if (m_tab == 5) buildCompare();
		else if (m_tab == 6) buildRules();
		else buildCode();
	}

	// ---------------- pestanas de ajustes ----------------
	void buildSettings() {
		m_defs = defsFor(m_tab);
		const int pages = std::max(1, static_cast<int>((m_defs.size() + kRows - 1) / kRows));
		m_page = std::clamp(m_page, 0, pages - 1);
		const float rowX = 16.f, ctrlX = 292.f, valX = 352.f;
		// panel de la derecha: vista previa / aviso
		{
			auto bg = CCDrawNode::create();
			rectDraw(bg, 392.f, 50.f, 96.f, H - 106.f, {0.f, 0.f, 0.f, 0.45f}, 0.8f, {0.35f, 0.35f, 0.45f, 1.f});
			m_dyn->addChild(bg);
			m_prev = CCDrawNode::create();
			m_dyn->addChild(m_prev, 1);
			auto t = label("Vista previa", "bigFont.fnt", 0.22f, kGray, {0.5f, 0.5f});
			t->setPosition({440.f, H - 64.f});
			m_dyn->addChild(t, 2);
		}
		for (int r = 0; r < kRows; r++) {
			int idx = m_page * kRows + r;
			if (idx >= static_cast<int>(m_defs.size())) break;
			Def& d = m_defs[idx];
			const float y = H - 70.f - r * 30.f;
			auto nl = label(d.name, "bigFont.fnt", 0.3f, d.measure ? ccColor3B{255, 200, 120} : kWhite, {0.f, 0.5f});
			nl->limitLabelWidth(200.f, 0.3f, 0.1f);
			nl->setPosition({rowX, y + 6.f});
			m_dyn->addChild(nl);
			auto ht = textArea(d.help, 0.38f, 230.f, kGray, 1);
			ht->setPosition({rowX, y - 1.f});
			m_dyn->addChild(ht);
			switch (d.kind) {
				case K_SLIDER: {
					auto vl = label("", "bigFont.fnt", 0.3f, kWhite, {0.f, 0.5f});
					vl->setPosition({valX, y + 2.f});
					m_dyn->addChild(vl);
					auto fmtV = [prec = d.prec](float v) { return prec <= 0 ? fmt::format("{:.0f}", v) : prec == 1 ? fmt::format("{:.1f}", v) : fmt::format("{:.2f}", v); };
					vl->setString(fmtV(*d.f).c_str());
					float* fp = d.f; float lo = d.lo, hi = d.hi, step = d.step;
					auto s = SliderNode::create(nullptr);
					s->setMin(d.lo); s->setMax(d.hi);
					s->setContentSize({100.f, 8.f});
					s->setValue(std::clamp(*d.f, d.lo, d.hi)); // antes de poner el aviso: si no, cambiaria el valor
					s->setSlideCallback([this, fp, vl, fmtV, lo, hi, step](SliderNode*, float v) {
						if (step > 0.f) v = lo + std::round((v - lo) / step) * step;
						*fp = std::clamp(v, lo, hi);
						vl->setString(fmtV(*fp).c_str());
						tun::touch();
						this->drawPreview();
					});
					s->setReleaseCallback([](SliderNode*, float) { tun::changed(); });
					s->setAnchorPoint({0.5f, 0.5f});
					s->setPosition({ctrlX, y + 2.f});
					m_dyn->addChild(s);
					// valor exacto con un toque
					auto ex = flatBtn("...", kDark, 18.f, [this, fp, lo, hi, step, name = d.name, help = d.help] {
						NumberPopup::open(name, help, lo, hi, step, *fp, [this, fp](float v) { *fp = v; tun::changed(); this->rebuild(); });
					}, 14.f, 0.28f);
					ex->setPosition({valX + 30.f, y + 2.f});
					m_dynMenu->addChild(ex);
					break;
				}
				case K_TOGGLE: {
					bool* bp = d.b;
					auto tg = CCMenuItemExt::createTogglerWithStandardSprites(0.55f, [this, bp](CCMenuItemToggler* t) {
						*bp = !t->isToggled();
						tun::changed();
						this->drawPreview();
					});
					tg->toggle(*bp);
					tg->setPosition({ctrlX, y + 2.f});
					m_dynMenu->addChild(tg);
					break;
				}
				case K_COLOR4: {
					ccColor4F* cp = d.c;
					auto btn = CCMenuItemExt::createSpriteExtra(swatch(*cp), [this, cp](CCMenuItemSpriteExtra* b) {
						auto pop = ColorPickPopup::create(toB(*cp));
						pop->setCallback([this, cp, b](ccColor4B const& c) {
							*cp = fromB(c);
							tun::changed();
							b->setNormalImage(swatch(*cp));
							this->drawPreview();
						});
						pop->show();
					});
					btn->setPosition({ctrlX, y + 2.f});
					m_dynMenu->addChild(btn);
					break;
				}
				case K_BUCKETS: {
					static const char* names[9] = {"0-1", "1-2", "2-3", "3-4", "4-5", "5-6", "6-8", "8-10", "10+"};
					for (int k = 0; k < 9; k++) {
						ccColor3B* col = &tun::base().bucketCol[k];
						auto btn = CCMenuItemExt::createSpriteExtra(swatch(c4(*col), 13.f), [this, col](CCMenuItemSpriteExtra* b) {
							auto pop = ColorPickPopup::create(*col);
							pop->setCallback([this, col, b](ccColor4B const& c) {
								*col = {c.r, c.g, c.b};
								tun::changed();
								b->setNormalImage(swatch(c4(*col), 13.f));
								this->drawPreview();
							});
							pop->show();
						});
						const float bx = 240.f + k * 16.5f;
						btn->setPosition({bx, y + 5.f});
						m_dynMenu->addChild(btn);
						auto nlb = label(names[k], "chatFont.fnt", 0.32f, kGray, {0.5f, 0.5f});
						nlb->setPosition({bx, y - 7.f});
						m_dyn->addChild(nlb);
					}
					break;
				}
			}
		}
		bottomBar(pages);
		drawPreview();
	}

	void drawPreview() {
		if (!m_prev) return;
		m_prev->clear();
		m_prev->removeAllChildren();
		const Tun& t = tun::base();
		const float x0 = 392.f, y0 = 50.f, w = 96.f, h = H - 106.f;
		if (m_tab == 0) {
			// jugador, camino de mantener (sube y choca) y de soltar (baja)
			const float sx = x0 + 14.f, sy = y0 + h * 0.45f;
			auto op = [&](ccColor4F c) { c.a *= t.trajOpac; return c; };
			CCPoint prevH = {sx, sy}, prevR = {sx, sy};
			CCPoint end;
			for (int i = 1; i <= 24; i++) {
				float u = i / 24.f;
				CCPoint ph = {sx + u * (w - 34.f) * std::min(1.f, t.trajSeg), sy + u * 70.f};
				CCPoint pr = {sx + u * (w - 26.f) * std::min(1.f, t.trajSeg), sy - 55.f * u * u};
				m_prev->drawSegment(prevH, ph, t.trajGrosor * 1.4f, op(t.colMant));
				m_prev->drawSegment(prevR, pr, t.trajGrosor * 1.4f, op(t.colSolt));
				prevH = ph; prevR = pr; end = ph;
			}
			if (t.trajCajas) {
				float s = 9.f * t.cajaEscala;
				rectDraw(m_prev, end.x - s, end.y - s, 2 * s, 2 * s, {0, 0, 0, 0}, t.cajaGrosor * 1.4f, op(t.colCaja));
				float si = 2 * s * t.interiorFrac;
				rectDraw(m_prev, end.x - si, end.y - si, 2 * si, 2 * si, {0, 0, 0, 0}, t.cajaGrosor * 0.7f, op(t.colInterior));
			}
			rectDraw(m_prev, sx - 6.f, sy - 6.f, 12.f, 12.f, {1.f, 0.85f, 0.2f, 1.f}, 0.8f, {0, 0, 0, 1});
		} else if (m_tab == 1) {
			const float cx = x0 + w * 0.62f, cy = y0 + h * 0.6f, k = 2.f;
			m_prev->drawCircle({cx + t.ringOffX * 0.5f, cy + t.ringOffY * 0.5f}, t.ringRadio * k, {0, 0, 0, 0}, t.ringGrosor * k, c4(t.bucketCol[2]), 40);
			auto l = label("2.5", "bigFont.fnt", t.ringTexto * k, t.bucketCol[2], {1.f, 0.5f});
			l->setPosition({cx + t.ringOffX * 0.5f + t.ringTextoX * k, cy + t.ringOffY * 0.5f + t.ringTextoY * k});
			m_prev->addChild(l);
			rectDraw(m_prev, cx - 5.f, cy - 5.f, 10.f, 10.f, {1.f, 0.85f, 0.2f, 0.9f}, 0.6f, {0, 0, 0, 1});
			for (int b = 0; b < 9; b++) {
				float yy = y0 + 14.f + b * 9.f;
				m_prev->drawDot({x0 + 12.f, yy}, 3.f, c4(t.bucketCol[b]));
			}
		} else if (m_tab == 2) {
			// pantalla en miniatura
			auto win = CCDirector::sharedDirector()->getWinSize();
			const float k = std::min((w - 8.f) / win.width, (h - 30.f) / win.height);
			const float ox = x0 + 4.f, oy = y0 + 8.f;
			rectDraw(m_prev, ox, oy, win.width * k, win.height * k, {0.1f, 0.12f, 0.2f, 1.f}, 0.6f, {0.5f, 0.5f, 0.6f, 1.f});
			float yy = win.height - t.cntArriba;
			for (int b = 8; b >= 0; b--) {
				rectDraw(m_prev, ox + t.cntX * k, oy + yy * k - 1.f, 60.f * (t.cntEscala / 0.42f) * k, 2.f, c4(t.bucketCol[b]), 0.f, {0, 0, 0, 0});
				yy -= t.cntFila;
			}
			float nw = 200.f * (t.notaEscala / 0.45f) * k;
			rectDraw(m_prev, ox + (win.width - t.notaDer) * k - nw, oy + (win.height - t.notaArriba) * k - 1.5f, nw, 3.f, {1.f, 0.86f, 0.35f, 1.f}, 0.f, {0, 0, 0, 0});
			rectDraw(m_prev, ox + t.pctX * k, oy + t.pctY * k - 1.f, 40.f * (t.pctEscala / 0.42f) * k, 2.f, {1, 1, 1, 1}, 0.f, {0, 0, 0, 0});
		} else if (m_tab == 3) {
			auto a = textArea("Estos ajustes CAMBIAN la medicion de frames (en naranja). Despues de cambiarlos, vuelve a analizar la macro.\n\nCon \"Restaurar\" vuelves a la v0.42.14.", 0.42f, w - 10.f, {255, 200, 120}, 0);
			a->setPosition({x0 + 5.f, y0 + h - 22.f});
			m_prev->addChild(a);
		}
	}

	void startMove() {
		auto scene = CCDirector::sharedDirector()->getRunningScene();
		if (!scene || !PlayLayer::get()) { note("Abre el editor desde un nivel para mover los elementos"); return; }
		Ref<PauseLayer> pause = scene->getChildByType<PauseLayer>(0);
		if (pause) pause->setVisible(false);
		// la ventana se cierra mientras mueves (si no, se queda con los toques) y vuelve al terminar
		Ref<CCScene> sc = scene;
		this->onClose(nullptr);
		auto layer = MoveLayer::create([pause] {
			if (pause) pause->setVisible(true);
			fpOpenEditor();
		});
		if (layer) sc->addChild(layer, 10000);
	}

	void openProfiles() {
		auto names = tun::profiles();
		std::vector<std::pair<std::string, std::string>> opts;
		opts.push_back({"+ Guardar actual", "Guarda todos tus ajustes y reglas de ahora con un nombre."});
		for (auto& n : names) opts.push_back({n, "Cargar este perfil (tus ajustes actuales se reemplazan)."});
		if (!names.empty()) opts.push_back({"Borrar uno...", "Elige un perfil para borrarlo."});
		ChoicePopup::open("Perfiles", opts, -1, [this, names](int i) {
			if (i == 0) {
				TextPopup::open("Nombre del perfil", "mi version buena", [this](std::string n) {
					if (tun::saveProfile(n)) note("Perfil guardado", NotificationIcon::Success);
				});
			} else if (i >= 1 && i <= static_cast<int>(names.size())) {
				if (tun::loadProfile(names[i - 1])) { this->rebuild(); note("Perfil cargado", NotificationIcon::Success); }
			} else {
				std::vector<std::pair<std::string, std::string>> del;
				for (auto& n : names) del.push_back({n, "Borrar este perfil."});
				ChoicePopup::open("Borrar perfil", del, -1, [names](int k) {
					if (k >= 0 && k < static_cast<int>(names.size())) { tun::deleteProfile(names[k]); note("Perfil borrado"); }
				});
			}
		});
	}

	// ---------------- pestana "Frame perfect" (que cuenta como FP, por vehiculo) ----------------
	struct FPRow { int par; const char* name; };
	static constexpr FPRow kFPRows[19] = {
		{RP_FP_UMBRAL, "Es frame perfect si la ventana es de hasta"},
		{RP_F_PINCHOS, "Tocar pinchos o sierras = perder"},
		{RP_F_BLOQUES, "Chocar con bloques = perder"},
		{RP_F_LIMITE, "Tocar el suelo o techo del nivel = perder"},
		{RP_F_RAMPAS, "Chocar con rampas = perder"},
		{RP_AGUANTE, "Aguantar despues de tu siguiente click"},
		{RP_RESCATE, "Tu siguiente click puede salvarte (rescate)"},
		{RP_RESCATE_FR, "Margen del rescate"},
		{RP_ISLAS, "Sumar islitas (huecos de 1 frame)"},
		{RP_HITMED, "Hitbox al medir"},
		{RP_SOLTAR, "Contar los soltar"},
		{RP_OCULTAR, "No mostrar clicks de mas de"},
		{RP_HB_ANCHO, "Hitbox: ancho"},
		{RP_HB_ALTO, "Hitbox: alto"},
		{RP_HB_X, "Hitbox: mover adelante/atras"},
		{RP_HB_Y, "Hitbox: mover arriba/abajo"},
		{RP_GRACIA, "Gracia al chocar (frames seguidos)"},
		{RP_INICIO, "Inicio del dibujo (click mas tarde)"},
		{RP_SOLO_DIBUJO, "Hitbox y gracia solo en el dibujo"},
	};
	static bool parMeasures(int par) {
		switch (par) {
			case RP_F_PINCHOS: case RP_F_BLOQUES: case RP_F_LIMITE: case RP_F_RAMPAS: case RP_AGUANTE:
			case RP_RESCATE: case RP_RESCATE_FR: case RP_ISLAS: case RP_HITMED:
			case RP_HB_ANCHO: case RP_HB_ALTO: case RP_HB_X: case RP_HB_Y: case RP_GRACIA: return true;
		}
		return false;
	}
	static const char* vehFrame(int m, bool on) {
		static const char* off[8] = {"gj_iconBtn_off_001.png", "gj_shipBtn_off_001.png", "gj_birdBtn_off_001.png", "gj_ballBtn_off_001.png",
			"gj_dartBtn_off_001.png", "gj_robotBtn_off_001.png", "gj_spiderBtn_off_001.png", "gj_swingBtn_off_001.png"};
		static const char* onf[8] = {"gj_iconBtn_on_001.png", "gj_shipBtn_on_001.png", "gj_birdBtn_on_001.png", "gj_ballBtn_on_001.png",
			"gj_dartBtn_on_001.png", "gj_robotBtn_on_001.png", "gj_spiderBtn_on_001.png", "gj_swingBtn_on_001.png"};
		return on ? onf[std::clamp(m, 0, 7)] : off[std::clamp(m, 0, 7)];
	}
	std::string fpSummary(TunEff const& e) {
		std::string where = fmt::format("{}{}", tun::vehName(m_fpVeh), m_fpSize == 1 ? " mini" : m_fpSize == 0 ? " normal" : "");
		std::vector<std::string> lose;
		if (e.falloPinchos) lose.push_back("pinchos");
		if (e.falloBloques) lose.push_back("bloques");
		if (e.falloLimite) lose.push_back("suelo/techo");
		if (e.falloRampas) lose.push_back("rampas");
		std::string l;
		for (size_t i = 0; i < lose.size(); i++) l += (i == 0 ? "" : i + 1 == lose.size() ? " y " : ", ") + lose[i];
		if (l.empty()) l = "nada";
		return fmt::format("En {}: frame perfect = hasta {:.1f} frames. Pierdes con {}{}. Aguanta hasta tu siguiente click{}. Rescate {}. Islitas {}. Hitbox {:.2f}x{:.2f}{}{}. Soltar {}.{}{}",
			where, e.fpUmbral, l, e.gracia > 0.f ? fmt::format(" (tocando {:.1f} frames seguidos)", e.gracia) : std::string(),
			e.aguante > 0 ? fmt::format(" + {} frames", e.aguante) : std::string(),
			e.rescate ? fmt::format("si ({} fr)", e.rescateFr) : std::string("no"), e.islas ? "si" : "no", e.hitMed * e.hbAncho, e.hitMed * e.hbAlto,
			(e.hbX != 0.f || e.hbY != 0.f) ? fmt::format(" movida ({:+.1f},{:+.1f})", e.hbX, e.hbY) : std::string(), e.soloDibujo ? " (solo dibujo)" : "",
			e.contarSoltar ? "si" : "no", e.ocultarMas > 0.f ? fmt::format(" Oculta los de mas de {:.1f}.", e.ocultarMas) : std::string(),
			e.inicio > 0.f ? fmt::format(" Dibujo: click {:.1f} frames mas tarde.", e.inicio) : std::string());
	}
	void buildFP() {
		const float yV = H - 64.f;
		// vehiculos
		auto hl = CCDrawNode::create();
		m_dyn->addChild(hl, 0);
		for (int m = 0; m < 8; m++) {
			const float x = 26.f + m * 30.f;
			CCNode* spr = CCSprite::createWithSpriteFrameName(vehFrame(m, m == m_fpVeh));
			if (!spr) spr = flatSprite(tun::vehName(m), m == m_fpVeh ? kBlue : kDark, 28.f, 16.f, 0.2f);
			else { float mx = std::max(spr->getContentSize().width, spr->getContentSize().height); if (mx > 0.f) spr->setScale(24.f / mx); }
			auto b = CCMenuItemExt::createSpriteExtra(spr, [this, m](CCMenuItemSpriteExtra*) { m_fpVeh = m; m_page = 0; this->rebuild(); });
			b->setPosition({x, yV});
			m_dynMenu->addChild(b);
			if (m == m_fpVeh) rectDraw(hl, x - 14.f, yV - 14.f, 28.f, 28.f, c4(kBlue, 0.25f), 1.f, c4(kBlue));
			bool custom = tun::fpRule(m, -1, false) || tun::fpRule(m, 0, false) || tun::fpRule(m, 1, false);
			if (custom) hl->drawDot({x + 11.f, yV + 11.f}, 2.5f, {1.f, 0.84f, 0.3f, 1.f});
		}
		// tamano
		static const char* sz[3] = {"Ambos", "Normal", "Mini"};
		for (int k = 0; k < 3; k++) {
			int val = k - 1;
			auto b = flatBtn(sz[k], m_fpSize == val ? kBlue : kDark, 46.f, [this, val] { m_fpSize = val; m_page = 0; this->rebuild(); }, 16.f, 0.26f);
			b->setPosition({288.f + k * 50.f, yV});
			m_dynMenu->addChild(b);
		}
		// contador dorado y quitar
		{
			Tun& t = tun::base();
			auto tg = CCMenuItemExt::createTogglerWithStandardSprites(0.42f, [this](CCMenuItemToggler* tt) {
				tun::base().fpMostrar = !tt->isToggled();
				tun::changed();
			});
			tg->toggle(t.fpMostrar);
			tg->setPosition({444.f, yV + 6.f});
			m_dynMenu->addChild(tg);
			auto l = label("Contador", "bigFont.fnt", 0.2f, {255, 215, 80}, {0.5f, 0.5f});
			l->setPosition({444.f, yV - 9.f});
			m_dyn->addChild(l);
			auto q = flatBtn("Quitar", kRed, 30.f, [this] {
				const std::string where = fmt::format("{}{}", tun::vehName(m_fpVeh), m_fpSize == 1 ? " mini" : m_fpSize == 0 ? " normal" : "");
				geode::createQuickPopup("Quitar", fmt::format("Se borra la regla de <cy>{}</c> y ese vehiculo vuelve a lo de fabrica.", where), "Cancelar", "Quitar", [this](FLAlertLayer*, bool y) {
					if (!y) return;
					tun::fpClear(m_fpVeh, m_fpSize);
					this->rebuild();
				});
			}, 16.f, 0.22f);
			q->setPosition({476.f, yV});
			m_dynMenu->addChild(q);
		}
		const TunEff& e = tun::eff(m_fpVeh, m_fpSize == 1, 1); // como se dibuja (igual que al medir salvo "solo en el dibujo")
		const int per = 5, n = 19;
		const int pages = (n + per - 1) / per;
		m_page = std::clamp(m_page, 0, pages - 1);
		for (int r = 0; r < per; r++) {
			int i = m_page * per + r;
			if (i >= n) break;
			const int par = kFPRows[i].par;
			const float y = H - 98.f - r * 27.f;
			const bool meas = parMeasures(par);
			auto bg = CCDrawNode::create();
			rectDraw(bg, 12.f, y - 12.f, W - 24.f, 24.f, {0.08f, 0.08f, 0.12f, 0.8f}, 0.5f, meas ? ccColor4F{0.55f, 0.4f, 0.2f, 1.f} : ccColor4F{0.25f, 0.28f, 0.4f, 1.f});
			m_dyn->addChild(bg);
			auto nl = label(kFPRows[i].name, "bigFont.fnt", 0.27f, meas ? ccColor3B{255, 200, 120} : kWhite, {0.f, 0.5f});
			nl->limitLabelWidth(320.f, 0.27f, 0.1f);
			nl->setPosition({20.f, y + 5.f});
			m_dyn->addChild(nl);
			auto ht = textArea(tun::parHelp(par), 0.32f, 330.f, kGray, 1);
			ht->setPosition({20.f, y - 1.f});
			m_dyn->addChild(ht);
			const float val = tun::effNum(e, par);
			const int veh = m_fpVeh, size = m_fpSize;
			auto after = [this, meas] {
				if (meas) note("Cambia la medicion: vuelve a analizar la macro");
				this->rebuild();
			};
			if (tun::parKind(par) == 0) {
				auto tg = CCMenuItemExt::createTogglerWithStandardSprites(0.5f, [veh, size, par, after](CCMenuItemToggler* t) {
					tun::fpSet(veh, size, par, t->isToggled() ? 0.f : 1.f);
					after();
				});
				tg->toggle(val != 0.f);
				tg->setPosition({400.f, y});
				m_dynMenu->addChild(tg);
				auto vl = label(val != 0.f ? "SI" : "NO", "bigFont.fnt", 0.28f, val != 0.f ? ccColor3B{110, 230, 110} : ccColor3B{255, 110, 110}, {0.f, 0.5f});
				vl->setPosition({420.f, y});
				m_dyn->addChild(vl);
			} else {
				RAct tmp; tmp.par = par; tmp.num = val;
				std::string vs = tun::actValue(tmp);
				auto b = flatBtn(vs, kOrange, 84.f, [veh, size, par, val, after] {
					float lo, hi, st; tun::parRange(par, lo, hi, st);
					NumberPopup::open(tun::parName(par), tun::parHelp(par), lo, hi, st, val, [veh, size, par, after](float v) {
						tun::fpSet(veh, size, par, v);
						after();
					});
				}, 16.f, 0.26f);
				b->setPosition({430.f, y});
				m_dynMenu->addChild(b);
			}
		}
		auto sum = textArea(fpSummary(e), 0.34f, W - 30.f, {200, 215, 240}, 2);
		sum->setPosition({16.f, 66.f});
		m_dyn->addChild(sum);
		bottomBar(pages);
	}

	// ---------------- pestana "Comparar" (con Mega Hack) ----------------
	static std::string vehLabel(int mode, bool mini) { return fmt::format("{}{}", tun::vehName(mode), mini ? " mini" : ""); }
	static std::string fmtFr(double v) { return fmt::format("{:.1f}", v); }
	static bool parseMH(std::string t, double& out) {
		for (auto& ch : t) if (ch == '-' || ch == '/' || ch == '\t') ch = ' ';
		while (!t.empty() && t.back() == ' ') t.pop_back();
		while (!t.empty() && t.front() == ' ') t.erase(0, 1);
		if (t.empty()) return false;
		if (t.find(' ') != std::string::npos) {
			std::istringstream in(t);
			long long a = 0, b = 0;
			if (!(in >> a >> b)) return false;
			out = std::abs(static_cast<double>(b - a)) / fpMacroDiv();
			return true;
		}
		for (auto& ch : t) if (ch == ',') ch = '.';
		try { size_t used = 0; out = std::stod(t, &used); return used > 0 && out >= 0.0; } catch (...) { return false; }
	}
	void askMH() {
		TextPopup::open("Frames de Mega Hack", "", [this](std::string txt) {
			double v = 0.0;
			if (!parseMH(txt, v)) { note("Escribe inicio y fin (ej: 29078 29116) o el valor (ej: 3.8)", NotificationIcon::Error); return; }
			std::string err = cmp::addCurrent(v);
			if (!err.empty()) note(err, NotificationIcon::Error);
			else note(fmt::format("Anotado: Mega Hack {:.1f}", v), NotificationIcon::Success);
			this->rebuild();
		});
	}
	void startSweepFlow() {
		auto& L = cmp::list();
		std::vector<std::pair<int, int>> vehs; // (modo, mini)
		for (auto& e : L) {
			std::pair<int, int> k{e.mode, e.mini ? 1 : 0};
			if (std::find(vehs.begin(), vehs.end(), k) == vehs.end()) vehs.push_back(k);
		}
		if (vehs.empty()) { note("Anota primero algun click de Mega Hack"); return; }
		std::vector<std::pair<std::string, std::string>> o;
		for (auto& v : vehs) {
			int n = 0, ok = 0;
			for (auto& e : L) if (e.mode == v.first && (e.mini ? 1 : 0) == v.second) { n++; if (cmp::matches(e)) ok++; }
			o.push_back({vehLabel(v.first, v.second), fmt::format("{} clicks anotados, {} iguales ahora.", n, ok)});
		}
		ChoicePopup::open("Buscar ajuste: vehiculo", o, -1, [this, vehs](int vi) {
			if (vi < 0 || vi >= static_cast<int>(vehs.size())) return;
			const int mode = vehs[vi].first, size = vehs[vi].second;
			struct Opt { int par; std::vector<float> vals; };
			static const std::vector<Opt> opts = {
				{RP_AGUANTE, {0, 1, 2, 3, 4, 6, 8, 10, 13, 16, 20}},
				{RP_HITMED, {0.7f, 0.8f, 0.85f, 0.9f, 0.95f, 1.f, 1.05f, 1.1f, 1.2f, 1.3f}},
				{RP_RESCATE_FR, {1, 3, 5, 8, 10, 13, 16, 20, 25, 30}},
				{RP_F_LIMITE, {1, 0}},
				{RP_F_RAMPAS, {1, 0}},
				{RP_F_BLOQUES, {1, 0}},
				{RP_ISLAS, {1, 0}},
				{RP_HB_ANCHO, {0.6f, 0.7f, 0.8f, 0.9f, 1.f, 1.1f, 1.2f, 1.3f}},
				{RP_HB_ALTO, {0.6f, 0.7f, 0.8f, 0.9f, 1.f, 1.1f, 1.2f, 1.3f}},
				{RP_HB_X, {-4, -3, -2, -1, 0, 1, 2, 3, 4}},
				{RP_HB_Y, {-4, -3, -2, -1, 0, 1, 2, 3, 4}},
				{RP_GRACIA, {0, 0.1f, 0.2f, 0.3f, 0.5f, 1, 1.5f, 2}},
			};
			std::vector<std::pair<std::string, std::string>> po;
			for (auto& op : opts) po.push_back({tun::parName(op.par), fmt::format("Prueba {} valores.", op.vals.size())});
			ChoicePopup::open("Buscar ajuste: que probar", po, -1, [this, mode, size](int pi) {
				if (pi < 0 || pi >= static_cast<int>(opts.size())) return;
				const auto op = opts[pi];
				int n = 0;
				for (auto& e : cmp::list()) if (e.mode == mode && (e.mini ? 1 : 0) == size) n++;
				geode::createQuickPopup("Buscar ajuste",
					fmt::format("Se va a medir <cy>{} veces</c> solo los <cy>{}</c> clicks de <cg>{}</c>, probando <cy>{}</c>. Al terminar vuelves aqui y eliges si lo aplicas (el ajuste queda como estaba hasta entonces).\n\nPausa = cancelar.",
						op.vals.size(), n, vehLabel(mode, size == 1), tun::parName(op.par)),
					"Cancelar", "Empezar", [this, mode, size, op](FLAlertLayer*, bool yes) {
						if (!yes) return;
						std::string err = cmp::sweep(mode, size, op.par, op.vals);
						if (!err.empty()) { note(err, NotificationIcon::Error); return; }
						this->onClose(nullptr);
					});
			});
		});
	}
	void buildCompare() {
		auto& L = cmp::list();
		cmp::refreshMod();
		// ---- derecha: click actual y resultado de la busqueda ----
		const float rx = 322.f, rw = W - rx - 12.f;
		{
			auto bg = CCDrawNode::create();
			rectDraw(bg, rx, 50.f, rw, H - 106.f, {0.f, 0.f, 0.f, 0.45f}, 0.8f, {0.35f, 0.35f, 0.45f, 1.f});
			m_dyn->addChild(bg);
		}
		float ry = H - 64.f;
		{
			auto t = label("Click donde pausaste", "bigFont.fnt", 0.22f, kGray, {0.f, 0.5f});
			t->setPosition({rx + 6.f, ry});
			m_dyn->addChild(t);
			ry -= 13.f;
			const int ci = fpCurrentClick();
			std::string info = "Reproduce la macro y pausa justo despues de un click.";
			if (ci >= 0) {
				double w = 0; bool cap = false, meas = false;
				fpResultOf(static_cast<size_t>(ci), w, cap, meas);
				std::string veh = "?";
				bool mini = false;
				if (auto pl = PlayLayer::get(); pl && pl->m_player1) {
					auto p = pl->m_player1;
					int m = p->m_isShip ? 1 : p->m_isBird ? 2 : p->m_isBall ? 3 : p->m_isDart ? 4 : p->m_isRobot ? 5 : p->m_isSpider ? 6 : p->m_isSwing ? 7 : 0;
					mini = p->m_vehicleSize < 1.f;
					veh = vehLabel(m, mini);
				}
				info = fmt::format("#{} ({}, {}): el mod marca {}", ci, veh, fpInputDown(static_cast<size_t>(ci)) ? "click" : "soltar",
					!meas ? std::string("?") : cap ? std::string("30+") : fmtFr(w));
			}
			auto a = textArea(info, 0.36f, rw - 10.f, {220, 225, 240}, 2);
			a->setPosition({rx + 6.f, ry + 5.f});
			m_dyn->addChild(a);
			ry -= 20.f;
			auto add = flatBtn("Anotar Mega Hack", ci >= 0 ? kGreen : kDark, rw - 16.f, [this, ci] {
				if (ci < 0) { note("Pausa justo despues de un click de la reproduccion"); return; }
				this->askMH();
			}, 17.f, 0.27f);
			add->setPosition({rx + rw / 2.f, ry});
			m_dynMenu->addChild(add);
			ry -= 18.f;
		}
		// resultado de la busqueda
		auto& rows = cmp::sweepRows();
		if (!rows.empty()) {
			const int par = cmp::sweepPar();
			auto t = label(fmt::format("{} ({})", tun::parName(par), vehLabel(cmp::sweepMode(), cmp::sweepSize() == 1)), "bigFont.fnt", 0.2f, {255, 200, 120}, {0.f, 0.5f});
			t->limitLabelWidth(rw - 10.f, 0.2f, 0.1f);
			t->setPosition({rx + 6.f, ry});
			m_dyn->addChild(t);
			ry -= 10.f;
			const float best = cmp::sweepBest();
			for (auto& r : rows) {
				RAct tmp; tmp.par = par; tmp.num = r.val;
				const bool isBest = !std::isnan(best) && r.val == best;
				const bool isBefore = std::abs(r.val - cmp::sweepBefore()) < 1e-4f;
				auto l = label(fmt::format("{}{}:  {} de {}{}", isBest ? "> " : "  ", tun::actValue(tmp), r.iguales, r.total, isBefore ? "  (antes)" : ""),
					"chatFont.fnt", 0.36f, isBest ? ccColor3B{120, 240, 120} : kGray, {0.f, 0.5f});
				l->setPosition({rx + 6.f, ry});
				m_dyn->addChild(l);
				ry -= 8.5f;
				if (ry < 74.f) break;
			}
			if (!std::isnan(best)) {
				RAct tmp; tmp.par = par; tmp.num = best;
				auto ap = flatBtn(fmt::format("Aplicar {}", tun::actValue(tmp)), kOrange, rw - 16.f, [this, par, best] {
					tun::fpSet(cmp::sweepMode(), cmp::sweepSize(), par, best);
					note("Aplicado. Pulsa \"Volver a medir\" para ver la tabla con ese ajuste", NotificationIcon::Success);
					this->rebuild();
				}, 16.f, 0.26f);
				ap->setPosition({rx + rw / 2.f, 62.f});
				m_dynMenu->addChild(ap);
			}
		}
		// ---- izquierda: tabla ----
		const float lx = 14.f, lw = rx - lx - 8.f;
		const int per = 6;
		const int pages = std::max(1, static_cast<int>((L.size() + per - 1) / per));
		m_page = std::clamp(m_page, 0, pages - 1);
		{
			const float hy = H - 62.f;
			const char* hd[5] = {"Click", "Vehiculo", "Mega Hack", "Mod", ""};
			const float hx[5] = {lx + 4.f, lx + 50.f, lx + 140.f, lx + 205.f, lx + 255.f};
			for (int k = 0; k < 4; k++) {
				auto l = label(hd[k], "bigFont.fnt", 0.22f, kGray, {0.f, 0.5f});
				l->setPosition({hx[k], hy});
				m_dyn->addChild(l);
			}
		}
		if (L.empty()) {
			auto a = textArea("Todavia no anotaste ningun click.\n\n1. Reproduce la macro y pausa justo despues de un click.\n2. Pulsa \"Anotar Mega Hack\" y escribe los frames de inicio y fin que te da Mega Hack (ej: 29078 29116) o el valor (3.8).\n3. Repite con varios clicks de distintos vehiculos.\n4. Cambia los ajustes y pulsa \"Volver a medir\": solo se miden esos clicks.", 0.4f, lw - 10.f, kGray, 0);
			a->setPosition({lx + 4.f, H - 76.f});
			m_dyn->addChild(a);
		}
		int ok = 0;
		for (auto& e : L) if (cmp::matches(e)) ok++;
		for (int r = 0; r < per; r++) {
			const int i = m_page * per + r;
			if (i >= static_cast<int>(L.size())) break;
			const CmpEntry& e = L[i];
			const float y = H - 80.f - r * 21.f;
			const bool same = cmp::matches(e);
			const bool valid = e.idx < fpMacroSize() && fpInputTick(e.idx) == e.tick;
			auto bg = CCDrawNode::create();
			rectDraw(bg, lx, y - 9.f, lw, 18.f, same ? ccColor4F{0.08f, 0.22f, 0.1f, 0.85f} : ccColor4F{0.25f, 0.08f, 0.08f, 0.85f}, 0.5f, {0.3f, 0.3f, 0.4f, 1.f});
			m_dyn->addChild(bg);
			auto put = [&](std::string const& t, float x, ccColor3B c) {
				auto l = label(t, "bigFont.fnt", 0.26f, c, {0.f, 0.5f});
				l->limitLabelWidth(84.f, 0.26f, 0.1f);
				l->setPosition({x, y});
				m_dyn->addChild(l);
			};
			put(fmt::format("#{}{}", e.idx, e.down ? "" : " s"), lx + 4.f, kWhite);
			put(vehLabel(e.mode, e.mini), lx + 50.f, kWhite);
			put(fmtFr(e.mh), lx + 140.f, {120, 200, 255});
			put(!valid ? std::string("otra macro") : !e.modOk ? std::string("?") : e.modCapped ? std::string("30+") : fmtFr(e.mod), lx + 205.f, same ? ccColor3B{120, 240, 120} : ccColor3B{255, 130, 120});
			put(same ? "SI" : "NO", lx + 252.f, same ? ccColor3B{120, 240, 120} : ccColor3B{255, 130, 120});
			auto x = flatBtn("x", kRed, 14.f, [this, i] { cmp::remove(static_cast<size_t>(i)); this->rebuild(); }, 14.f, 0.3f);
			x->setPosition({lx + lw - 10.f, y});
			m_dynMenu->addChild(x);
		}
		// resumen y botones
		auto sum = label(fmt::format("Iguales: {} de {}  (tolerancia {:.2f})", ok, L.size(), cmp::tolerance()), "bigFont.fnt", 0.24f,
			ok == static_cast<int>(L.size()) && !L.empty() ? ccColor3B{120, 240, 120} : kWhite, {0.f, 0.5f});
		sum->setPosition({lx + 4.f, 82.f});
		m_dyn->addChild(sum);
		auto again = flatBtn("Volver a medir", kGreen, 100.f, [this] {
			std::string err = cmp::measure();
			if (!err.empty()) { note(err, NotificationIcon::Error); return; }
			note("Midiendo solo los clicks de la lista... (pausa = cancelar)");
			this->onClose(nullptr);
		}, 18.f, 0.28f);
		again->setPosition({lx + 54.f, 62.f});
		m_dynMenu->addChild(again);
		auto sw = flatBtn("Buscar ajuste", kOrange, 100.f, [this] { this->startSweepFlow(); }, 18.f, 0.28f);
		sw->setPosition({lx + 160.f, 62.f});
		m_dynMenu->addChild(sw);
		bottomBar(pages);
	}

	// ---------------- pestana de reglas (bloques) ----------------
	void buildRules() {
		auto& rules = tun::rules();
		const int per = 2;
		const int pages = std::max(1, static_cast<int>((rules.size() + per - 1) / per));
		m_page = std::clamp(m_page, 0, pages - 1);
		auto add = flatBtn("+ Nueva regla", kGreen, 100.f, [this] {
			Rule r;
			r.titulo = "Mi regla";
			r.conds.push_back({RV_VEHICULO, false, 0});
			r.acts.push_back({RP_HITMED, 1.f});
			tun::rules().push_back(r);
			tun::changed();
			m_page = 999;
			this->rebuild();
		}, 18.f, 0.3f);
		add->setPosition({66.f, H - 62.f});
		m_dynMenu->addChild(add);
		auto help = textArea("Toca un bloque para cambiarlo.  Azul = condicion (SI...),  verde = que cambia (ENTONCES),  naranja = su valor.  Las reglas se aplican en orden: la de abajo gana.", 0.38f, 360.f, kGray, 2);
		help->setPosition({124.f, H - 54.f});
		m_dyn->addChild(help);
		for (int k = 0; k < per; k++) {
			int idx = m_page * per + k;
			if (idx >= static_cast<int>(rules.size())) break;
			buildCard(idx, H - 76.f - k * 92.f);
		}
		if (rules.empty()) {
			auto l = label("No hay reglas. Pulsa \"+ Nueva regla\" o \"Restaurar\".", "bigFont.fnt", 0.3f, kGray, {0.5f, 0.5f});
			l->setPosition({W / 2.f, H / 2.f});
			m_dyn->addChild(l);
		}
		bottomBar(pages);
	}

	void buildCard(int idx, float top) {
		auto& rules = tun::rules();
		Rule& r = rules[idx];
		const float x0 = 14.f, w = W - 28.f, h = 86.f;
		auto bg = CCDrawNode::create();
		rectDraw(bg, x0, top - h, w, h, r.on ? ccColor4F{0.1f, 0.1f, 0.14f, 0.95f} : ccColor4F{0.07f, 0.07f, 0.08f, 0.8f}, 0.8f, r.on ? ccColor4F{0.3f, 0.35f, 0.55f, 1.f} : ccColor4F{0.25f, 0.25f, 0.25f, 1.f});
		m_dyn->addChild(bg);
		// encendida
		auto tg = CCMenuItemExt::createTogglerWithStandardSprites(0.45f, [this, idx](CCMenuItemToggler* t) {
			auto& rs = tun::rules();
			if (idx < static_cast<int>(rs.size())) rs[idx].on = !t->isToggled();
			tun::changed();
			this->rebuild();
		});
		tg->toggle(r.on);
		tg->setPosition({x0 + 12.f, top - 11.f});
		m_dynMenu->addChild(tg);
		// titulo (toca para renombrar)
		std::string tt = r.titulo + (r.fabrica ? "  (de fabrica)" : "");
		auto tl = label(tt, "bigFont.fnt", 0.32f, r.on ? kWhite : kGray, {0.f, 0.5f});
		tl->limitLabelWidth(230.f, 0.32f, 0.1f);
		auto tb = CCMenuItemExt::createSpriteExtra(tl, [this, idx](CCMenuItemSpriteExtra*) {
			auto& rs = tun::rules();
			if (idx >= static_cast<int>(rs.size())) return;
			TextPopup::open("Nombre de la regla", rs[idx].titulo, [this, idx](std::string n) {
				auto& rs2 = tun::rules();
				if (idx < static_cast<int>(rs2.size()) && !n.empty()) { rs2[idx].titulo = n; tun::changed(); this->rebuild(); }
			});
		});
		tb->setAnchorPoint({0.f, 0.5f});
		tb->setPosition({x0 + 24.f, top - 11.f});
		m_dynMenu->addChild(tb);
		// subir, bajar, borrar
		auto up = flatBtn("Subir", kDark, 40.f, [this, idx] { auto& rs = tun::rules(); if (idx > 0) { std::swap(rs[idx], rs[idx - 1]); tun::changed(); this->rebuild(); } }, 14.f, 0.25f);
		up->setPosition({x0 + w - 122.f, top - 11.f});
		m_dynMenu->addChild(up);
		auto dn = flatBtn("Bajar", kDark, 40.f, [this, idx] { auto& rs = tun::rules(); if (idx + 1 < static_cast<int>(rs.size())) { std::swap(rs[idx], rs[idx + 1]); tun::changed(); this->rebuild(); } }, 14.f, 0.25f);
		dn->setPosition({x0 + w - 78.f, top - 11.f});
		m_dynMenu->addChild(dn);
		auto del = flatBtn("Borrar", kRed, 42.f, [this, idx] {
			auto& rs = tun::rules();
			if (idx >= static_cast<int>(rs.size())) return;
			std::string msg = rs[idx].fabrica ? "Es una regla <co>de fabrica</c>: sin ella el mod mide distinto a la v0.42.14 (\"Restaurar\" la devuelve). ¿Borrarla?" : "¿Borrar esta regla?";
			geode::createQuickPopup("Borrar regla", msg, "Cancelar", "Borrar", [this, idx](FLAlertLayer*, bool yes) {
				auto& rs2 = tun::rules();
				if (!yes || idx >= static_cast<int>(rs2.size())) return;
				rs2.erase(rs2.begin() + idx);
				tun::changed();
				this->rebuild();
			});
		}, 14.f, 0.25f);
		del->setPosition({x0 + w - 32.f, top - 11.f});
		m_dynMenu->addChild(del);

		// bloques en fila (se parten en varias lineas si no caben)
		float cx = x0 + 10.f, cy = top - 32.f;
		const float maxX = x0 + w - 10.f;
		auto place = [&](CCNode* spr, std::function<void()> cb) {
			float sw = spr->getContentSize().width;
			if (cx + sw > maxX) { cx = x0 + 10.f; cy -= 19.f; }
			CCMenuItemSpriteExtra* b;
			if (cb) b = CCMenuItemExt::createSpriteExtra(spr, [cb](CCMenuItemSpriteExtra*) { cb(); });
			else b = CCMenuItemSpriteExtra::create(spr, nullptr, nullptr);
			if (!cb) b->setEnabled(false);
			b->setPosition({cx + sw / 2.f, cy});
			m_dynMenu->addChild(b);
			cx += sw + 3.f;
		};
		auto chip = [&](std::string const& t, ccColor3B c) { return flatSprite(t, c, 0.f, 15.f, 0.27f); };
		bool hasCond = false;
		for (auto& c : r.conds) if (c.var != RV_SIEMPRE) hasCond = true;
		place(chip(hasCond ? "SI" : "SIEMPRE", {80, 80, 95}), nullptr);
		for (int ci = 0; ci < static_cast<int>(r.conds.size()); ci++) {
			RCond c = r.conds[ci];
			if (c.var == RV_SIEMPRE) continue;
			if (ci > 0 && hasCond) {
				bool prevReal = false;
				for (int q = 0; q < ci; q++) if (r.conds[q].var != RV_SIEMPRE) prevReal = true;
				if (prevReal) place(chip("y", {80, 80, 95}), nullptr);
			}
			place(chip(tun::varName(c.var), kBlue), [this, idx, ci] {
				std::vector<std::pair<std::string, std::string>> o;
				for (int v = 0; v < RV_COUNT; v++) o.push_back({tun::varName(v), tun::varHelp(v)});
				auto& rs = tun::rules();
				ChoicePopup::open("Condicion", o, rs[idx].conds[ci].var, [this, idx, ci](int v) {
					auto& rs2 = tun::rules();
					if (idx >= static_cast<int>(rs2.size()) || ci >= static_cast<int>(rs2[idx].conds.size())) return;
					rs2[idx].conds[ci].var = v; rs2[idx].conds[ci].val = 0;
					tun::changed(); this->rebuild();
				});
			});
			place(chip(c.neg ? "no es" : "es", kBlue), [this, idx, ci] {
				auto& rs = tun::rules();
				rs[idx].conds[ci].neg = !rs[idx].conds[ci].neg;
				tun::changed(); this->rebuild();
			});
			place(chip(tun::varValue(c.var, c.val), kOrange), [this, idx, ci] {
				auto& rs = tun::rules();
				RCond cc = rs[idx].conds[ci];
				std::vector<std::pair<std::string, std::string>> o;
				for (int v = 0; v < tun::varCount(cc.var); v++) o.push_back({tun::varValue(cc.var, v), ""});
				ChoicePopup::open(tun::varName(cc.var), o, cc.val, [this, idx, ci](int v) {
					auto& rs2 = tun::rules();
					if (idx >= static_cast<int>(rs2.size()) || ci >= static_cast<int>(rs2[idx].conds.size())) return;
					rs2[idx].conds[ci].val = v;
					tun::changed(); this->rebuild();
				});
			});
			place(chip("x", kRed), [this, idx, ci] {
				auto& rs = tun::rules();
				rs[idx].conds.erase(rs[idx].conds.begin() + ci);
				tun::changed(); this->rebuild();
			});
		}
		place(chip("+ condicion", kDark), [this, idx] {
			auto& rs = tun::rules();
			rs[idx].conds.erase(std::remove_if(rs[idx].conds.begin(), rs[idx].conds.end(), [](RCond const& c) { return c.var == RV_SIEMPRE; }), rs[idx].conds.end());
			rs[idx].conds.push_back({RV_VEHICULO, false, 0});
			tun::changed(); this->rebuild();
		});
		place(chip("ENTONCES", {80, 80, 95}), nullptr);
		for (int ai = 0; ai < static_cast<int>(r.acts.size()); ai++) {
			RAct a = r.acts[ai];
			place(chip(tun::parName(a.par), kGreen), [this, idx, ai] {
				std::vector<std::pair<std::string, std::string>> o;
				for (int p = 0; p < RP_COUNT; p++) o.push_back({tun::parName(p), tun::parHelp(p)});
				auto& rs = tun::rules();
				ChoicePopup::open("Que cambia", o, rs[idx].acts[ai].par, [this, idx, ai](int p) {
					auto& rs2 = tun::rules();
					if (idx >= static_cast<int>(rs2.size()) || ai >= static_cast<int>(rs2[idx].acts.size())) return;
					RAct& x = rs2[idx].acts[ai];
					x.par = p;
					const Tun& t = tun::base();
					switch (p) {
						case RP_RESCATE: case RP_ISLAS: case RP_CAJAS: case RP_ALT: x.num = 1.f; break;
						case RP_RESCATE_FR: x.num = 10.f; break;
						case RP_HITMED: case RP_CAJA_ESC: case RP_LARGO: x.num = 1.f; break;
						case RP_GROSOR: x.num = t.trajGrosor; break;
						case RP_COL_MANT: x.col = toB(t.colMant); break;
						case RP_COL_SOLT: x.col = toB(t.colSolt); break;
					}
					tun::changed(); this->rebuild();
				});
			});
			place(chip("=", {80, 80, 95}), nullptr);
			std::string val = tun::actValue(a);
			CCNode* vs;
			if (tun::parKind(a.par) == 2) {
				vs = CCNode::create();
				auto inner = chip("      ", kOrange);
				vs->setContentSize(inner->getContentSize());
				inner->setPosition(inner->getContentSize() / 2.f);
				vs->addChild(inner);
				auto sw = swatch(fromB(a.col), 10.f);
				sw->setPosition(inner->getContentSize() / 2.f);
				vs->addChild(sw);
			} else vs = chip(val, kOrange);
			place(vs, [this, idx, ai] {
				auto& rs = tun::rules();
				RAct x = rs[idx].acts[ai];
				int kind = tun::parKind(x.par);
				if (kind == 0) {
					rs[idx].acts[ai].num = x.num != 0.f ? 0.f : 1.f;
					tun::changed(); this->rebuild();
				} else if (kind == 1) {
					float lo, hi, st; tun::parRange(x.par, lo, hi, st);
					NumberPopup::open(tun::parName(x.par), tun::parHelp(x.par), lo, hi, st, x.num, [this, idx, ai](float v) {
						auto& rs2 = tun::rules();
						if (idx >= static_cast<int>(rs2.size()) || ai >= static_cast<int>(rs2[idx].acts.size())) return;
						rs2[idx].acts[ai].num = v;
						tun::changed(); this->rebuild();
					});
				} else {
					auto pop = ColorPickPopup::create(x.col);
					pop->setCallback([this, idx, ai](ccColor4B const& c) {
						auto& rs2 = tun::rules();
						if (idx >= static_cast<int>(rs2.size()) || ai >= static_cast<int>(rs2[idx].acts.size())) return;
						rs2[idx].acts[ai].col = c;
						tun::changed();
						this->rebuild();
					});
					pop->show();
				}
			});
			place(chip("x", kRed), [this, idx, ai] {
				auto& rs = tun::rules();
				rs[idx].acts.erase(rs[idx].acts.begin() + ai);
				tun::changed(); this->rebuild();
			});
		}
		place(chip("+ accion", kDark), [this, idx] {
			auto& rs = tun::rules();
			rs[idx].acts.push_back({RP_CAJA_ESC, 1.f});
			tun::changed(); this->rebuild();
		});
		// la regla en una frase
		auto sent = textArea(tun::ruleSentence(r), 0.38f, w - 20.f, r.on ? ccColor3B{200, 210, 230} : kGray, 1);
		sent->setPosition({x0 + 10.f, top - h + 13.f});
		m_dyn->addChild(sent);
	}

	// ---------------- pestana de codigo ----------------
	void buildCode() {
		if (!m_toolsChecked) { m_tools = checkTools(); m_toolsChecked = true; }
		m_sections = scanSections();
		const float y1 = H - 60.f;
		auto yes = [](bool b) { return b ? ccColor3B{110, 230, 110} : ccColor3B{255, 100, 100}; };
		struct It { const char* n; bool ok; };
		std::string sdkName = m_tools.sdk ? fmt::format("SDK {}", m_tools.sdkVer) : std::string("SDK Geode");
		bool sdkOk = m_tools.sdk && m_tools.sdkVer == "5.10.1";
		It its[5] = {{"Visual Studio C++", m_tools.vs}, {"Clang", m_tools.clang}, {"CMake", m_tools.cmake}, {"Geode CLI", m_tools.cli}, {sdkName.c_str(), sdkOk}};
		float x = 16.f;
		for (auto& it : its) {
			auto l = label(fmt::format("{}: {}", it.n, it.ok ? "SI" : "NO"), "bigFont.fnt", 0.24f, yes(it.ok), {0.f, 0.5f});
			l->setPosition({x, y1});
			m_dyn->addChild(l);
			x += l->getScaledContentWidth() + 10.f;
		}
		auto rev = flatBtn("Revisar", kDark, 52.f, [this] { m_tools = checkTools(); this->rebuild(); }, 15.f, 0.26f);
		rev->setPosition({W - 40.f, y1});
		m_dynMenu->addChild(rev);
		const bool allOk = m_tools.vs && m_tools.clang && m_tools.cmake && m_tools.cli && sdkOk;

		const float y2 = H - 80.f;
		auto guide = flatBtn("Guia para instalar", allOk ? kDark : kOrange, 112.f, [] { MDPopup::create("Instalar herramientas", kGuide, "Cerrar")->show(); }, 18.f, 0.28f);
		guide->setPosition({72.f, y2});
		m_dynMenu->addChild(guide);
		auto folder = flatBtn("Abrir carpeta", kDark, 90.f, [] {
			std::error_code ec;
			if (!std::filesystem::exists(srcDir(), ec)) { note("No esta la carpeta del codigo (geode/fp-src)", NotificationIcon::Error); return; }
			{ const std::string sd = fpp::pathStr(srcDir()); geode::utils::file::openFolder(asp::fs::PathView(sd)); } // v0.61.14
		}, 18.f, 0.28f);
		folder->setPosition({178.f, y2});
		m_dynMenu->addChild(folder);
		const bool running = g_comp.state == 1;
		auto comp = flatBtn(running ? "Compilando..." : "Compilar y actualizar", running ? kDark : kGreen, 130.f, [this, allOk] {
			if (g_comp.state == 1) return;
			std::error_code ec;
			if (!std::filesystem::exists(srcDir() / "compilar.bat", ec)) { note("No esta compilar.bat en geode/fp-src", NotificationIcon::Error); return; }
			if (!allOk) {
				geode::createQuickPopup("Faltan programas", "Todavia falta instalar algo (lo que sale en <cr>NO</c>). Abre la <cy>Guia para instalar</c>.", "Cerrar", "Ver guia", [](FLAlertLayer*, bool g2) {
					if (g2) MDPopup::create("Instalar herramientas", kGuide, "Cerrar")->show();
				});
				return;
			}
			startCompile();
			this->rebuild();
		}, 18.f, 0.28f);
		comp->setPosition({298.f, y2});
		m_dynMenu->addChild(comp);
		auto back = flatBtn("Volver a la anterior", kRed, 112.f, [] {
			std::error_code ec;
			std::vector<std::filesystem::path> bs;
			for (auto& e : std::filesystem::directory_iterator(backupDir(), ec)) if (e.path().extension() == ".geode") bs.push_back(e.path());
			std::sort(bs.begin(), bs.end());
			if (bs.empty()) { note("Todavia no hay versiones anteriores guardadas"); return; }
			auto last = bs.back();
			geode::createQuickPopup("Volver a la anterior", fmt::format("Se pone otra vez la version de antes de tu ultima compilacion (<cy>{}</c>). Despues reinicia el juego.", fpp::pathStr(last.filename())), "Cancelar", "Volver", [last](FLAlertLayer*, bool yes) {
				if (!yes) return;
				std::error_code ec2;
				std::filesystem::copy_file(last, fpp::pkgPath(), std::filesystem::copy_options::overwrite_existing, ec2);
				if (ec2) { note("No se pudo: " + ec2.message(), NotificationIcon::Error); return; }
				std::filesystem::remove(last, ec2);
				note("Listo. Reinicia el juego.", NotificationIcon::Success);
			});
		}, 18.f, 0.28f);
		back->setPosition({W - 70.f, y2});
		m_dynMenu->addChild(back);

		// lista de partes del codigo
		const int per = 4;
		const int pages = std::max(1, static_cast<int>((m_sections.size() + per - 1) / per));
		m_page = std::clamp(m_page, 0, pages - 1);
		if (m_sections.empty()) {
			auto a = textArea(fmt::format("No encontre el codigo en:\n{}\n\nTiene que estar ahi la carpeta \"fp-src\" con el codigo del mod.", fpp::pathStr(srcDir())), 0.45f, W - 40.f, kGray, 0);
			a->setPosition({20.f, H - 100.f});
			m_dyn->addChild(a);
		}
		for (int k = 0; k < per; k++) {
			int i = m_page * per + k;
			if (i >= static_cast<int>(m_sections.size())) break;
			const Section& s = m_sections[i];
			const float y = H - 106.f - k * 34.f;
			auto bg = CCDrawNode::create();
			rectDraw(bg, 14.f, y - 26.f, W - 28.f, 31.f, {0.1f, 0.1f, 0.14f, 0.9f}, 0.6f, {0.25f, 0.28f, 0.4f, 1.f});
			m_dyn->addChild(bg);
			auto tl = label(s.title, "bigFont.fnt", 0.28f, kWhite, {0.f, 0.5f});
			tl->limitLabelWidth(300.f, 0.28f, 0.1f);
			tl->setPosition({22.f, y - 3.f});
			m_dyn->addChild(tl);
			auto fl = label(fmt::format("{}  linea {}", fpp::pathStr(s.file.filename()), s.line), "chatFont.fnt", 0.36f, kGray, {1.f, 0.5f});
			fl->setPosition({W - 120.f, y - 3.f});
			m_dyn->addChild(fl);
			auto ex = textArea(s.explain, 0.36f, W - 160.f, {190, 195, 210}, 1);
			ex->setPosition({22.f, y - 9.f});
			m_dyn->addChild(ex);
			auto ver = flatBtn("Ver", kDark, 36.f, [this, s] { this->showCode(s); }, 15.f, 0.26f);
			ver->setPosition({W - 92.f, y - 11.f});
			m_dynMenu->addChild(ver);
			auto ed = flatBtn("Editar", kBlue, 46.f, [s] { openInEditor(s.file, s.line); }, 15.f, 0.26f);
			ed->setPosition({W - 46.f, y - 11.f});
			m_dynMenu->addChild(ed);
		}
		pagerAt(pages, H - 246.f + 2.f);

		// estado de la compilacion
		m_compPhase = label("", "bigFont.fnt", 0.26f, kGray, {0.f, 0.5f});
		m_compPhase->setPosition({16.f, 38.f});
		m_dyn->addChild(m_compPhase);
		int st = g_comp.state.load();
		std::string res, errFile; int errLine = 0;
		{ std::lock_guard l(g_comp.mx); res = g_comp.result; errFile = g_comp.errFile; errLine = g_comp.errLine; }
		if (st == 0) m_compPhase->setString("Cambia el codigo con \"Editar\", guarda (Ctrl+S) y pulsa \"Compilar y actualizar\".");
		else if (st == 2) { m_compPhase->setString("Compilacion terminada"); m_compPhase->setColor({110, 230, 110}); }
		else if (st == 3) { m_compPhase->setString("La compilacion fallo"); m_compPhase->setColor({255, 110, 110}); }
		if (!res.empty()) {
			m_compRes = textArea(res, 0.42f, W - 150.f, st == 2 ? ccColor3B{170, 240, 170} : ccColor3B{255, 190, 170}, 2);
			m_compRes->setPosition({16.f, 30.f});
			m_dyn->addChild(m_compRes);
		}
		if (st == 3) {
			auto reg = flatBtn("Ver registro", kDark, 70.f, [] { openInEditor(srcDir() / "compilar-registro.txt", 1); }, 15.f, 0.25f);
			reg->setPosition({W - 46.f, 20.f});
			m_dynMenu->addChild(reg);
			if (!errFile.empty()) {
				auto go = flatBtn("Ir al error", kOrange, 66.f, [errFile, errLine] { openInEditor(errFile, errLine); }, 15.f, 0.25f);
				go->setPosition({W - 120.f, 20.f});
				m_dynMenu->addChild(go);
			}
		}
		m_lastCompState = st;
	}

	void showCode(Section const& s) {
		std::string txt = readLines(s.file, s.line, 26);
		auto pop = MDPopup::create(s.title, "```\n" + txt + "```\n\n*Para cambiarlo pulsa* **Editar** *(se abre en tu editor de texto en esta linea).*", "Cerrar", "Editar", [s](bool ed) { if (ed) openInEditor(s.file, s.line); });
		pop->show();
	}

public:
	static EditorPopup* create(int tab = 0) {
		auto r = new EditorPopup();
		r->m_tab = std::clamp(tab, 0, kTabs - 1);
		if (r->init()) { r->autorelease(); return r; }
		delete r;
		return nullptr;
	}
	void onClose(CCObject* o) override {
		tun::save();
		Popup::onClose(o);
	}
};

} // namespace

void fpOpenEditor() {
	
	if (auto p = EditorPopup::create()) p->show();
}

void fpOpenEditorTab(int tab) {
	if (auto p = EditorPopup::create(tab)) p->show();
}
