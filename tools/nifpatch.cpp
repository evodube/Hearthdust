// Hearthdust - tries src/NifPatch.cpp on real meshes outside the game.
//   g++ -O2 -std=c++20 -Isrc tools/nifpatch.cpp src/NifPatch.cpp -o tools/nifpatch
//   tools/nifpatch fxdustburstsm.nif out.nif
#include "NifPatch.h"

#include <cstdio>
#include <fstream>
#include <iterator>

int main(int argc, char** argv)
{
	if (argc < 3) {
		std::fprintf(stderr, "usage: nifpatch in.nif out.nif\n");
		return 2;
	}
	std::ifstream             f(argv[1], std::ios::binary);
	std::vector<std::uint8_t> in((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
	const auto                r = NifPatch::SelfRunning(in);
	if (!r.ok) {
		std::fprintf(stderr, "%s: %s\n", argv[1], r.error.c_str());
		return 1;
	}
	std::ofstream o(argv[2], std::ios::binary);
	o.write(reinterpret_cast<const char*>(r.bytes.data()), static_cast<std::streamsize>(r.bytes.size()));
	std::printf("%s: %d sequence(s), %d controllers rewired, %d pulses widened, %zu -> %zu bytes\n", argv[1], r.sequences, r.controllers, r.widened, in.size(), r.bytes.size());
	return 0;
}
