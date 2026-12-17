flac = {
	source = path.join(dependencies.basePath, "flac"),
}

function flac.import()
	links { "flac" }
	flac.includes()
end

function flac.includes()
	includedirs {
		path.join(flac.source, "include"),
	}

	defines {
		"FLAC__NO_DLL",
	}
end

function flac.project()
	project "flac"
		language "C"

		flac.includes()

		includedirs {
			path.join(flac.source, "src/libFLAC/include"),
		}

		files {
			path.join(flac.source, "src/libFLAC/*.c"),
			path.join(flac.source, "src/share/win_utf8_io/win_utf8_io.c"),
		}

		removefiles {
			path.join(flac.source, "src/libFLAC/*_intrin_*.c"),
			path.join(flac.source, "src/libFLAC/ogg_*.c"),
		}

		defines {
			"FLAC__NO_ASM",
			"FLAC__HAS_OGG=0",
			"HAVE_STDINT_H",
			"HAVE_INTTYPES_H",
			"PACKAGE_VERSION=\"1.5.0\"",
			"_CRT_SECURE_NO_WARNINGS",
		}

		floatingpoint "Fast"
		warnings "Off"
		kind "StaticLib"
end

table.insert(dependencies, flac)
