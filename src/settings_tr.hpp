// Traduce la pagina de ajustes del mod. Geode saca los nombres y descripciones de mod.json y no
// deja cambiarlos; mientras una ventana emergente esta abierta se buscan los ajustes de este mod
// y se cambia su nombre por el del otro idioma, y el boton de informacion abre la descripcion
// traducida. Solo mira ventanas emergentes (nunca el nivel) y cada ajuste se toca una vez.
#pragma once
#include <Geode/Geode.hpp>
#include <Geode/ui/MDPopup.hpp>

struct SettingTr { const char* key; const char* name; const char* desc; };

namespace settings_tr {
	inline const SettingTr* gTable = nullptr;
	inline size_t gCount = 0;
	inline bool (*gActive)() = nullptr;

	inline const SettingTr* find(const std::string& key) {
		for (size_t i = 0; i < gCount; i++) if (key == gTable[i].key) return &gTable[i];
		return nullptr;
	}

	class Translator : public cocos2d::CCObject {
	public:
		void onDesc(cocos2d::CCObject* sender) {
			auto node = geode::cast::typeinfo_cast<cocos2d::CCNode*>(sender);
			auto key = node ? geode::cast::typeinfo_cast<cocos2d::CCString*>(node->getUserObject("tr-key"_spr)) : nullptr;
			auto e = key ? find(key->getCString()) : nullptr;
			if (!e) return;
			geode::MDPopup::create(true, e->name, e->desc, "OK")->show();
		}
		// v0.61.17: en Geode 6 el boton de informacion es un geode::Button (ya no tiene setTarget); se prueba cada forma conocida
		template <class B>
		void bindDesc(B* btn) {
			if constexpr (requires { btn->setTarget(this, menu_selector(Translator::onDesc)); }) {
				btn->setTarget(this, menu_selector(Translator::onDesc));
			} else if constexpr (requires { btn->setCallback([this](B* b) { this->onDesc(b); }); }) {
				btn->setCallback([this](B* b) { this->onDesc(b); });
			} else if constexpr (requires { btn->setActivateCallback([this](B* b) { this->onDesc(b); }); }) {
				btn->setActivateCallback([this](B* b) { this->onDesc(b); });
			}
		}
		void walk(cocos2d::CCNode* node, int depth) {
			if (!node || depth > 14) return;
			if (auto sn = geode::cast::typeinfo_cast<geode::SettingNodeV3*>(node)) {
				auto setting = sn->getSetting();
				if (!setting || setting->getModID() != geode::Mod::get()->getID() || sn->getUserObject("tr-done"_spr)) return;
				sn->setUserObject("tr-done"_spr, cocos2d::CCBool::create(true));
				auto e = find(setting->getKey());
				if (!e) return;
				if (auto label = sn->getNameLabel()) label->setString(e->name);
				if (auto btn = sn->getDescriptionButton(); btn && e->desc[0]) {
					btn->setUserObject("tr-key"_spr, cocos2d::CCString::create(e->key));
					this->bindDesc(btn);
				}
				if (auto menu = sn->getNameMenu()) menu->updateLayout();
				return;
			}
			if (auto children = node->getChildren()) {
				for (unsigned i = 0; i < children->count(); i++) this->walk(static_cast<cocos2d::CCNode*>(children->objectAtIndex(i)), depth + 1);
			}
		}
		void tick(float) {
			if (!gActive || !gActive()) return;
			auto scene = cocos2d::CCDirector::sharedDirector()->getRunningScene();
			auto children = scene ? scene->getChildren() : nullptr;
			if (!children) return;
			for (unsigned i = 0; i < children->count(); i++) {
				auto child = static_cast<cocos2d::CCNode*>(children->objectAtIndex(i));
				if (geode::cast::typeinfo_cast<FLAlertLayer*>(child)) this->walk(child, 0);
			}
		}
	};

	// Llamar una vez al cargar el mod.
	inline void install(const SettingTr* table, size_t count, bool (*active)()) {
		gTable = table; gCount = count; gActive = active;
		geode::Loader::get()->queueInMainThread([] {
			static Translator* tr = new Translator();
			cocos2d::CCDirector::sharedDirector()->getScheduler()->scheduleSelector(schedule_selector(Translator::tick), tr, 0.15f, false);
		});
	}
}
