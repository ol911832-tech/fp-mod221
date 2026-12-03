#pragma once
// v0.58.3: lo que las flechas de frames del editor de niveles (editor_flechas.cpp) leen del ultimo analisis.
// Solo lectura: no cambia nada del conteo.
#include <string>
#include <vector>
#include <cocos2d.h>

struct FPFineEdge {
	bool early = false;    // borde de antes (si no, el de despues)
	double vyF = 0.0;      // unidades por frame que se movia el jugador en vertical en el paso donde chocaba
	double dxF = 0.0;      // y en horizontal (para el aviso de lado)
	bool above = false;    // el jugador pasaba por encima del objeto (si no, por debajo)
	float pMinX = 0.f, pMaxX = 0.f; // hitbox del jugador en ese paso (x)
	float oMinX = 0.f, oMaxX = 0.f; // hitbox del objeto en el analisis (x)
	float oMidX = 0.f, oMidY = 0.f; // centro de la hitbox del objeto en el analisis
	// v0.58.4: el borde con las hitbox de verdad: dos pruebas de decimales que mueren en el mismo paso (la hitbox del
	// jugador en ese paso, ya girada) y el objeto; con eso se calcula donde quedaria el borde con el objeto movido
	bool model = false;
	double edgeSub = 0.0;  // el borde medido: primer (antes) o ultimo (despues) subtiming que pasa
	double subA = 0.0, subB = 0.0;
	cocos2d::CCPoint boxA[4], boxB[4];
	cocos2d::CCRect obj;   // hitbox del objeto en el analisis
	int nFail = 0;         // pruebas que mueren en ese paso (diagnostico)
	int hb = 0;            // v0.58.6: que hitbox del jugador choca: 0 girada, 1 sin girar, 2 sin girar a 0.3 (wave)
	double edgeEx = 0.0;   // v0.58.7: el borde exacto (NaN si el analisis no lo midio)
};
struct FPFineQuery {
	bool levelOk = false;  // hay un analisis de este nivel
	bool hasCbf = false;   // con decimales y sus caminos (la pantallita del conteo encendida)
	int click = -1;        // el click cuyo borde decide ese objeto
	double cbf = -1.0;     // su CBF en el analisis
	double loEx = 0.0, hiEx = 0.0; // v0.58.7: sus bordes exactos (NaN si no se midieron); CBF exacto = hiEx - loEx
	std::vector<FPFineEdge> edges; // los bordes de ese click que decide el objeto (1 o 2)
};
FPFineQuery fpFineEdgesFor(int levelID, const std::string& levelName, const cocos2d::CCRect& objRect);

// v0.58.8: el modelo con los caminos: todas las pruebas de decimales del click (camino tick a tick) y los pinchos que habia
// cerca en el analisis. Con eso el editor calcula los dos bordes con TODOS los pinchos donde estan ahora (no solo el que
// marcaba el borde), asi mover uno y luego otro, o que el borde pase a decidirlo otro pincho, sale bien.
struct FPFineProbe {
	double sub = 0.0;              // subtiming (frames respecto a tu click)
	signed char ok = -1;           // 1 pasa, 0 muere
	bool bot = false;              // la salvo el bot experimental (su camino acaba donde choca)
	int t0 = 0;                    // tick del primer punto respecto a tu click
	std::vector<cocos2d::CCPoint> pts; // un punto por tick
	bool hasObj = false;           // muere contra un objeto (si no: suelo, techo o sin dato)
	cocos2d::CCRect obj;           // su hitbox en el analisis
	int objType = -1;              // su tipo (2 = pincho)
	bool hasPRect = false;         // hitbox sin girar del jugador al chocar
	cocos2d::CCRect prect;
	bool hasBox = false;           // v0.59.0: la hitbox girada del jugador al chocar (4 esquinas)
	cocos2d::CCPoint box[4];
	std::vector<float> rot;        // v0.59.0: giro del jugador en cada punto (vacio si no se guardo)
};
struct FPFineHaz {
	cocos2d::CCRect rect;
	int id = 0;
	bool noTouch = false;
	float rot = 0.f;
	// v0.59.0: la forma con la que choca el juego: sierras (radio > 0, circulo desde su centro) y pinchos girados
	// (no de 90 en 90: caja girada); los demas, su caja
	float radius = 0.f;
	cocos2d::CCPoint center;
	bool oriented = false;
	cocos2d::CCPoint obb[4];
};
struct FPFinePaths {
	bool levelOk = false, hasCbf = false;
	int click = -1;
	bool byDeath = false;          // el objeto mataba alguna prueba de ese click (si no: solo pasa cerca)
	double cbf = -1.0, lo = 0.0, hi = 0.0; // CBF del analisis; primer y ultimo subtiming que pasan
	double loEx = 0.0, hiEx = 0.0; // bordes exactos (NaN si no)
	int gridN = 1000;              // trozos por frame del analisis
	std::string mode;              // v0.59.0: vehiculo en el click ("cubo", "nave", ...)
	bool fixRadius = false;        // v0.59.0: opcion del nivel "Fix Radius Collision" en el analisis
	std::vector<FPFineProbe> probes;
	bool hazOk = false;            // hay foto de los pinchos del analisis (analisis hecho con v0.58.8 o mas)
	std::vector<FPFineHaz> haz;
};
FPFinePaths fpFinePathsFor(int levelID, const std::string& levelName, const cocos2d::CCRect& objRect);
