// v0.56.0: avisos del mod (ver toast.hpp). Arriba a la derecha, uno debajo de otro (el nuevo arriba), con icono, titulo
// del tipo, el texto en varias lineas y una rayita que se acorta con el tiempo que le queda. Entran deslizandose desde
// la derecha y salen igual, desvaneciendose; los demas se acomodan suaves.
#include "toast.hpp"
#include "lang.hpp"
#include <algorithm>
#include <unordered_map>
#include <vector>

using namespace geode::prelude;

namespace fptoast {
namespace {

constexpr float kW = 200.f;
constexpr float kMargin = 6.f;
constexpr int kTagRoot = 0x46505431;
constexpr int kTagMove = 0x4650;
constexpr int kTagLife = 0x4651;

struct Item {
	Ref<CCLayerRGBA> node;
	std::string text;
	float h = 0.f;
	bool leaving = false;
};
std::vector<Item> g_items;

float lineH(const char* f) {
	static std::unordered_map<std::string, float> c;
	auto it = c.find(f);
	if (it != c.end()) return it->second;
	auto l = CCLabelBMFont::create("Ag", f);
	const float h = l ? l->getContentSize().height : 16.f;
	c[f] = h > 0.f ? h : 16.f;
	return c[f];
}
CCLabelBMFont* lbl(const std::string& t, bool big, float pt, ccColor3B col) {
	const char* f = big ? "fpbig.fnt"_spr : "fptxt.fnt"_spr;
	auto l = CCLabelBMFont::create(t.c_str(), f);
	if (!l) { f = big ? "bigFont.fnt" : "chatFont.fnt"; l = CCLabelBMFont::create(t.c_str(), f); }
	l->setScale(pt / lineH(f));
	l->setColor(col);
	return l;
}
float width(const std::string& t, bool big, float pt) {
	auto l = lbl(t, big, pt, {255, 255, 255});
	return l->getContentSize().width * l->getScale();
}
std::vector<std::string> wrap(const std::string& text, float pt, float maxW) {
	std::vector<std::string> out;
	size_t p = 0;
	while (p <= text.size()) {
		size_t e = text.find('\n', p);
		if (e == std::string::npos) e = text.size();
		const std::string para = text.substr(p, e - p);
		std::string line;
		size_t q = 0;
		while (q <= para.size()) {
			size_t sp = para.find(' ', q);
			if (sp == std::string::npos) sp = para.size();
			const std::string word = para.substr(q, sp - q);
			const std::string cand = line.empty() ? word : line + " " + word;
			if (!line.empty() && width(cand, false, pt) > maxW) { out.push_back(line); line = word; }
			else line = cand;
			q = sp + 1;
		}
		out.push_back(line);
		p = e + 1;
	}
	return out;
}

std::string clean(std::string t) {
	const std::string pre = "FP Counter: ";
	if (t.rfind(pre, 0) == 0) t = t.substr(pre.size());
	// sin las etiquetas de color de las ventanas de GD (<cy>...</c>)
	std::string o;
	for (size_t i = 0; i < t.size(); i++) {
		if (t[i] == '<') {
			const size_t j = t.find('>', i);
			if (j != std::string::npos && j - i <= 4) { i = j; continue; }
		}
		o += t[i];
	}
	if (!o.empty() && o[0] >= 'a' && o[0] <= 'z') o[0] = static_cast<char>(o[0] - 'a' + 'A');
	return o;
}

CCNode* container() {
	auto scene = CCDirector::sharedDirector()->getRunningScene();
	if (!scene) return nullptr;
	if (auto c = scene->getChildByTag(kTagRoot)) return c;
	auto c = CCNode::create();
	c->setTag(kTagRoot);
	scene->addChild(c, 100001);
	return c;
}

void layout() {
	const auto win = CCDirector::sharedDirector()->getWinSize();
	float y = win.height - kMargin;
	for (auto it = g_items.rbegin(); it != g_items.rend(); ++it) { // el mas nuevo arriba
		if (it->leaving) continue;
		const CCPoint target{win.width - kMargin, y};
		it->node->stopActionByTag(kTagMove);
		auto mv = CCEaseSineOut::create(CCMoveTo::create(0.22f, target));
		mv->setTag(kTagMove);
		it->node->runAction(mv);
		y -= it->h + 5.f;
	}
}

void dismiss(CCLayerRGBA* node) {
	auto it = std::find_if(g_items.begin(), g_items.end(), [&](const Item& i) { return i.node == node; });
	if (it == g_items.end() || it->leaving) return;
	it->leaving = true;
	node->stopAllActions();
	Ref<CCLayerRGBA> keep(node);
	node->runAction(CCSequence::create(
		CCSpawn::create(CCEaseSineIn::create(CCMoveBy::create(0.25f, {kW + 24.f, 0.f})), CCFadeOut::create(0.25f), nullptr),
		CallFuncExt::create([keep] {
			keep->removeFromParent();
			g_items.erase(std::remove_if(g_items.begin(), g_items.end(), [&](const Item& i) { return i.node == keep; }), g_items.end());
			layout();
		}),
		nullptr));
	layout();
}

void startLife(CCLayerRGBA* node, CCNode* bar, float secs) {
	node->stopActionByTag(kTagLife);
	Ref<CCLayerRGBA> keep(node);
	auto life = CCSequence::create(CCDelayTime::create(secs), CallFuncExt::create([keep] { dismiss(keep); }), nullptr);
	life->setTag(kTagLife);
	node->runAction(life);
	if (bar) {
		bar->stopAllActions();
		bar->setScaleX(1.f);
		bar->runAction(CCScaleTo::create(secs, 0.f, 1.f));
	}
}

} // namespace

void show(std::string text, NotificationIcon icon, float secs) {
	auto box = container();
	if (!box) return;
	// los de otra escena ya no existen
	g_items.erase(std::remove_if(g_items.begin(), g_items.end(), [&](const Item& i) { return !i.node || i.node->getParent() != box; }), g_items.end());
	const std::string t = clean(std::move(text));
	const float life = std::clamp(std::max(secs, 2.5f + static_cast<float>(t.size()) * 0.045f), 2.f, 9.f);
	// el mismo aviso otra vez: se queda el que hay y vuelve a empezar su tiempo
	for (auto& i : g_items) {
		if (!i.leaving && i.text == t) {
			startLife(i.node, i.node->getChildByTag(7), life);
			i.node->stopActionByTag(kTagMove + 9);
			auto pop = CCSequence::create(CCScaleTo::create(0.08f, 1.04f), CCScaleTo::create(0.12f, 1.f), nullptr);
			pop->setTag(kTagMove + 9);
			i.node->runAction(pop);
			return;
		}
	}

	ccColor3B accent{90, 170, 255};
	const char* title = TL("Aviso", "Notice");
	const char* iconFile = "toast_info.png"_spr;
	switch (icon) {
		case NotificationIcon::Success: accent = {100, 230, 110}; title = TL("Listo", "Done"); iconFile = "toast_ok.png"_spr; break;
		case NotificationIcon::Warning: accent = {255, 190, 60}; title = TL("Atención", "Warning"); iconFile = "toast_warn.png"_spr; break;
		case NotificationIcon::Error: accent = {255, 90, 90}; title = "Error"; iconFile = "toast_err.png"_spr; break;
		default: accent = {90, 170, 255}; title = TL("Aviso", "Notice"); iconFile = "toast_info.png"_spr; break;
	}

	const float textX = 34.f, textW = kW - textX - 10.f, pt = 10.5f;
	const auto lines = wrap(t, pt, textW);
	const float bodyH = lines.size() * pt * 0.95f;
	const float h = std::max(40.f, 8.f + 13.f + 3.f + bodyH + 9.f);

	auto node = CCLayerRGBA::create();
	node->setCascadeOpacityEnabled(true);
	node->setContentSize({kW, h});
	node->ignoreAnchorPointForPosition(false);
	node->setAnchorPoint({1.f, 1.f});

	if (auto sh = cocos2d::extension::CCScale9Sprite::create("square02_small.png")) {
		sh->setContentSize({kW + 2.f, h + 2.f});
		sh->setPosition({kW / 2.f + 1.5f, h / 2.f - 2.f});
		sh->setColor({0, 0, 0});
		sh->setOpacity(120);
		node->addChild(sh);
	}
	if (auto bg = cocos2d::extension::CCScale9Sprite::create("GJ_square05.png")) {
		bg->setContentSize({kW * 2.f, h * 2.f});
		bg->setScale(0.5f);
		bg->setPosition({kW / 2.f, h / 2.f});
		bg->setColor({52, 60, 104});
		node->addChild(bg);
	}
	if (auto strip = cocos2d::extension::CCScale9Sprite::create("square02b_small.png")) {
		strip->setContentSize({8.f, (h - 10.f) * 2.f});
		strip->setScale(0.5f);
		strip->setPosition({7.f, h / 2.f});
		strip->setColor(accent);
		node->addChild(strip);
	}
	if (auto ic = CCSprite::create(iconFile)) {
		ic->setScale(20.f / std::max(1.f, ic->getContentSize().width));
		ic->setPosition({21.f, h - 18.f});
		node->addChild(ic);
	}
	auto tl = lbl(title, true, 13.f, accent);
	tl->setAnchorPoint({0.f, 1.f});
	tl->setPosition({textX, h - 5.f});
	node->addChild(tl);
	auto who = lbl("FP Counter", false, 8.5f, {150, 160, 190});
	who->setAnchorPoint({1.f, 1.f});
	who->setPosition({kW - 8.f, h - 7.f});
	node->addChild(who);
	float y = h - 21.f;
	for (auto& ln : lines) {
		auto l = lbl(ln, false, pt, {228, 234, 250});
		l->setAnchorPoint({0.f, 1.f});
		l->setPosition({textX, y});
		node->addChild(l);
		y -= pt * 0.95f;
	}
	auto bar = CCLayerColor::create({accent.r, accent.g, accent.b, 210}, kW - 20.f, 1.6f);
	bar->ignoreAnchorPointForPosition(false);
	bar->setAnchorPoint({0.f, 0.f});
	bar->setPosition({12.f, 3.5f});
	bar->setTag(7);
	node->addChild(bar);

	const auto win = CCDirector::sharedDirector()->getWinSize();
	node->setPosition({win.width + kW, win.height - kMargin});
	node->setOpacity(0);
	box->addChild(node);
	node->runAction(CCFadeIn::create(0.18f));
	g_items.push_back({node, t, h, false});
	// como mucho 4 a la vez
	int alive = 0;
	for (auto& i : g_items) if (!i.leaving) alive++;
	for (auto& i : g_items) {
		if (alive <= 4) break;
		if (!i.leaving) { dismiss(i.node); alive--; }
	}
	startLife(node, bar, life);
	layout();
}

}
