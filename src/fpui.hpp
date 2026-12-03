#pragma once
// v0.59.0: los textos, botones y fondos con el estilo del panel del mod (fuente del mod, tarjetas, boton de cerrar),
// para usarlos fuera de main.cpp (la ventana del boton "auto" de las flechas del editor).
#include <Geode/Geode.hpp>
#include <Geode/ui/Button.hpp>
#include <string>
cocos2d::CCLabelBMFont* fpUiText(const std::string& t, bool big, float pt, cocos2d::ccColor3B c = {255, 255, 255});
cocos2d::CCNode* fpUiParagraph(const std::string& t, bool big, float pt, float maxW, cocos2d::ccColor3B c);
void fpUiFit(cocos2d::CCLabelBMFont* l, float maxW);
cocos2d::CCNode* fpUiBtn(const std::string& t, const char* tex, float minW, float pt, float h, float maxW = 0.f);
cocos2d::CCNode* fpUiCardBg(float w, float h, GLubyte op, cocos2d::ccColor3B col);
void fpUiCloseBtn(CCMenuItemSpriteExtra* btn);
void fpUiCloseBtn(geode::Button* btn); // v0.61.14: m_closeBtn de Popup en Geode 6
