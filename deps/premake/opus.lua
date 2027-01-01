opus = {
	source = path.join(dependencies.basePath, "opus"),
}

function opus.import()
	links { "opus" }
	opus.includes()
end

function opus.includes()
	includedirs {
		path.join(opus.source, "include"),
	}
end

function opus.project()
	project "opus"
		language "C"

		opus.includes()

		includedirs {
			opus.source,
			path.join(opus.source, "celt"),
			path.join(opus.source, "silk"),
			path.join(opus.source, "silk/float"),
		}

		files {
			path.join(opus.source, "celt/*.c"),
			path.join(opus.source, "silk/*.c"),
			path.join(opus.source, "silk/float/*.c"),
			path.join(opus.source, "src/*.c"),
		}

		removefiles {
			path.join(opus.source, "celt/opus_custom_demo.c"),
			path.join(opus.source, "src/opus_demo.c"),
			path.join(opus.source, "src/opus_compare.c"),
			path.join(opus.source, "src/repacketizer_demo.c"),
		}

		defines {
			"OPUS_BUILD",
			"USE_ALLOCA",
			"PACKAGE_VERSION=\"1.5.2\"",
			"_CRT_SECURE_NO_WARNINGS",
		}

		warnings "Off"
		kind "StaticLib"
end

table.insert(dependencies, opus)
