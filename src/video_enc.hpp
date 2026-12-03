// v0.55.0: grabacion de video (modo video del panel). Codifica a MP4 (H.264 + AAC) con Media Foundation de Windows,
// sin programas externos. El audio es la cancion del nivel, leida con el FMOD del juego.
#pragma once
#include <cstdint>
#include <string>
#include <filesystem>

namespace fpvid {

struct Config {
	std::filesystem::path path;  // archivo .mp4 de salida
	int width = 1920, height = 1080, fps = 60;
	uint32_t bitrate = 24000000;
	std::string audioFile;       // cancion del nivel ("" = sin audio)
	double audioOffset = 0.0;    // segundo de la cancion en el que empieza el nivel
	double audioStartAt = 0.0;   // segundo del video en el que empieza el nivel (antes: silencio)
	float musicVolume = 1.f;     // v0.56.1: volumen de la cancion (0..1)
	bool wantAudio = false;      // v0.56.1: pista de audio aunque no haya cancion (para las campanas)
};

// Empieza un video. false (con el motivo en err) si Windows no puede crear el codificador.
bool start(const Config& cfg, std::string& err);
// Un cuadro: BGRA de abajo arriba (como glReadPixels), width*height*4 bytes.
bool frame(const uint8_t* bgraBottomUp);
// Cierra el archivo (escribe lo que falta). Devuelve los cuadros escritos.
int finish();
// v0.56.1: un sonido (ogg, wav...) mezclado en el audio del video en el segundo atSeconds, con su volumen (0..1).
// Hay que llamarlo antes de que se escriba ese trozo de audio (el audio va unas decimas por detras del video).
void addSound(const std::string& file, double atSeconds, float volume);
bool active();
int frames();
std::string lastError();
// carpeta de Videos del usuario + "FP Counter"
std::filesystem::path videosDir();

}
