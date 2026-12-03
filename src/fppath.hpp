#pragma once
// v0.61.14: Geode 6 cambio todas las rutas a asp::fs::Path y quito geode::utils::string::pathToString.
// Estas funciones pasan de una a otra por texto UTF-8, para que el resto del codigo siga usando std::filesystem.
#include <Geode/Geode.hpp>
#include <filesystem>
#include <string>

namespace fpp {

// asp::fs::Path / PathView (o lo que tenga .string()) -> std::filesystem::path
template <class P>
inline std::filesystem::path toStd(P const& p) {
	const std::string s(p.string());
	return std::filesystem::path(std::u8string(reinterpret_cast<char8_t const*>(s.data()), s.size()));
}

// std::filesystem::path -> asp::fs::Path
inline asp::fs::Path fromStd(std::filesystem::path const& p) {
	const auto u = p.u8string();
	const std::string s(reinterpret_cast<char const*>(u.data()), u.size());
	return asp::fs::Path(s);
}

// std::filesystem::path -> texto UTF-8 (lo que hacia pathToString)
inline std::string pathStr(std::filesystem::path const& p) {
	const auto u = p.u8string();
	return std::string(reinterpret_cast<char const*>(u.data()), u.size());
}

inline std::filesystem::path geodeDir() { return toStd(geode::dirs::getGeodeDir()); }
inline std::filesystem::path logDir() { return toStd(geode::dirs::getGeodeLogDir()); }
inline std::filesystem::path saveDir() { return toStd(geode::Mod::get()->getSaveDir()); }
inline std::filesystem::path resDir() { return toStd(geode::Mod::get()->getResourcesDir()); }
inline std::filesystem::path pkgPath() { return toStd(geode::Mod::get()->getPackagePath()); }

} // namespace fpp
