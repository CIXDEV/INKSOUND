# SPDX-License-Identifier: GPL-2.0-or-later

target_sources(inkscape_base PRIVATE
	sound-engine.cpp
	sound-engine.h
	sound-settings.cpp
	sound-settings.h
	sound-transport.cpp
	sound-transport.h
	sound-scan.h
	sound-scheduler.cpp
	sound-scheduler.h
	column-sampler.cpp
	column-sampler.h
	shape-voice.cpp
	shape-voice.h
	voice-registry.cpp
	voice-registry.h
	voice-command.h
	spsc-queue.h

	audio/audio-device.cpp
	audio/audio-device.h

	actions/actions-sound.cpp
	actions/actions-sound.h

	ui/sound-tab.cpp
	ui/sound-tab.h
	ui/canvas-playhead.cpp
	ui/canvas-playhead.h
	ui/transport-bar.cpp
	ui/transport-bar.h
)

# miniaudio (vendored single header). Silence warnings from the vendored TU.
set_source_files_properties(
	${CMAKE_CURRENT_SOURCE_DIR}/audio/audio-device.cpp
	PROPERTIES
		COMPILE_OPTIONS "-Wno-unused-function;-Wno-unused-variable;-Wno-implicit-fallthrough;-Wno-unused-parameter;-Wno-sign-compare;-Wno-tautological-compare;-Wno-shorten-64-to-32"
)

if(APPLE)
	# miniaudio's Core Audio backend links against these frameworks.
	target_link_libraries(inkscape_base PRIVATE
		"-framework CoreAudio"
		"-framework CoreFoundation"
		"-framework AudioUnit"
		"-framework AudioToolbox"
	)
endif()
