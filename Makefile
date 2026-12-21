CXX ?= g++
CORE := Source/Tideline/Core
OBJ := .work/obj
DESKTOP := $(wildcard Linux/*.cpp)
GAME := $(wildcard $(CORE)/*.cpp)
COMMON := $(patsubst %.cpp,$(OBJ)/%.o,$(GAME))
DRAW := $(patsubst %.cpp,$(OBJ)/%.o,$(DESKTOP))
TIDELINE_TOOLS ?= $(HOME)/.local/opt/tideline-tools
INC := $(TIDELINE_TOOLS)/usr/include
CPPFLAGS += -I$(CORE) -I Linux -isystem $(INC) -isystem $(INC)/x86_64-linux-gnu -DGL_GLEXT_PROTOTYPES
CXXFLAGS += -std=c++20 -O3 -g1 -fno-math-errno -Wall -Wextra -Wpedantic -MMD -MP
LIBS := -l:libSDL2-2.0.so.0 -l:libGL.so.1 -l:libz.so.1 -pthread
.PHONY: all test survey demo
all: Linux/Tideline
Linux/Tideline: $(COMMON) $(DRAW)
	$(CXX) $^ -o $@ $(LIBS)
$(OBJ)/%.o: %.cpp
	@mkdir -p $(@D)
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -c $< -o $@
.work/test: $(COMMON) $(OBJ)/Tests/Play.o
	$(CXX) $^ -o $@
.work/survey: $(OBJ)/$(CORE)/Islands.o $(OBJ)/$(CORE)/DistrictGround.o $(OBJ)/Tests/Survey.o
	$(CXX) $^ -o $@
test: .work/boulevard-test .work/districts .work/companion .work/objects .work/streets .work/flight .work/sound-test .work/test .work/survey .work/fleet-test .work/races .work/jobs .work/tour .work/navigation .work/people .work/showcase .work/marina-test
	.work/boulevard-test
	.work/survey
	.work/districts
	.work/test
	.work/companion
	.work/objects
	.work/streets
	.work/flight
	.work/sound-test
	.work/fleet-test
	.work/races
	.work/marina-test
	.work/jobs
	.work/tour
	.work/navigation
	.work/people
	.work/showcase
.work/races: $(COMMON) $(OBJ)/Tests/Races.o
	$(CXX) $^ -o $@
.PHONY: tournament
.work/marina-test: $(COMMON) $(OBJ)/Tests/Marina.o
	$(CXX) $^ -o $@
tournament: .work/marina-test
	.work/marina-test
survey: .work/survey
	.work/survey
.work/IslandRoutes.txt: Raw/Expansion/Districts.json.gz Tests/IslandRoutes.py Tools/districts.py
	@mkdir -p .work
	python3 Tests/IslandRoutes.py $@
.work/districts: $(COMMON) $(OBJ)/Tests/Districts.o | .work/IslandRoutes.txt
	$(CXX) $^ -o $@
.PHONY: pins
.work/free-pins: $(COMMON) $(OBJ)/Tests/FreePins.o
	$(CXX) $^ -o $@
pins: .work/free-pins
	.work/free-pins
demo: Linux/Tideline
	./Play.sh
.PHONY: boulevard-probe
.work/boulevard-probe: $(COMMON) $(OBJ)/Linux/Renderer.o $(OBJ)/Tools/BoulevardProbe.o
	$(CXX) $^ -o $@ $(LIBS)
boulevard-probe: .work/boulevard-probe
	.work/boulevard-probe
-include $(OBJ)/Tools/BoulevardProbe.d
-include $(COMMON:.o=.d) $(DRAW:.o=.d) $(wildcard $(OBJ)/Tests/*.d)
.work/fleet-test: $(COMMON) $(OBJ)/Tests/Fleet.o
	$(CXX) $^ -o $@
.work/preview: $(COMMON) $(OBJ)/Linux/Renderer.o $(OBJ)/Tests/Preview.o
	$(CXX) $^ -o $@ $(LIBS)
.PHONY: stress sanitize
.work/soak: $(COMMON) $(OBJ)/Tests/Soak.o
	$(CXX) $^ -o $@
stress: .work/soak
	.work/soak
SANFLAGS := -fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer
SANCORE := $(patsubst %.cpp,.work/san/%.o,$(GAME))
SANOBJ := $(SANCORE) .work/san/Tests/Soak.o .work/san/Tests/Marina.o
.work/san/%.o: %.cpp
	@mkdir -p $(@D)
	$(CXX) -std=c++20 -g1 -O1 $(CPPFLAGS) $(SANFLAGS) -MMD -MP -c $< -o $@
.work/sanitize: $(SANCORE) .work/san/Tests/Soak.o
	$(CXX) $(SANFLAGS) $^ -o $@
.work/sanitize-tournament: $(SANCORE) .work/san/Tests/Marina.o
	$(CXX) $(SANFLAGS) $^ -o $@
sanitize: .work/sanitize .work/sanitize-tournament
	ASAN_OPTIONS=detect_leaks=1 .work/sanitize-tournament
	ASAN_OPTIONS=detect_leaks=1 .work/sanitize 20000
-include $(SANOBJ:.o=.d)
.work/jobs: $(COMMON) $(OBJ)/Tests/Jobs.o
	$(CXX) $^ -o $@
.work/tour: $(COMMON) $(OBJ)/Tests/Tour.o
	$(CXX) $^ -o $@
.work/navigation: $(COMMON) $(OBJ)/Tests/Navigation.o
	$(CXX) $^ -o $@

.PHONY: walkways
.work/walkways: $(OBJ)/$(CORE)/Islands.o $(OBJ)/$(CORE)/DistrictGround.o $(OBJ)/Tools/walkways.o
	$(CXX) $^ -o $@
walkways: .work/walkways
	.work/walkways
	mv -- .work/Walks.td Content/DriveData/Walks.td
-include $(OBJ)/Tools/walkways.d
.work/people: $(COMMON) $(OBJ)/Tests/People.o
	$(CXX) $^ -o $@
.work/showcase: $(COMMON) $(OBJ)/Tests/Showcase.o
	$(CXX) $^ -o $@

.PHONY: gamepad
gamepad: .work/pad
	.work/pad
.work/pad: $(COMMON) $(OBJ)/Linux/Controls.o $(OBJ)/Tests/Gamepad.o
	$(CXX) $^ -o $@ -l:libSDL2-2.0.so.0

.PHONY: boarding
boarding: .work/boarding
	.work/boarding
.work/boarding: $(COMMON) $(OBJ)/Linux/Renderer.o $(OBJ)/Tests/Boarding.o
	$(CXX) $^ -o $@ $(LIBS)

.PHONY: splash
splash: .work/splash
	.work/splash
.work/splash: $(COMMON) $(OBJ)/Linux/Renderer.o $(OBJ)/Tools/Splash.o
	$(CXX) $^ -o $@ $(LIBS)
-include $(OBJ)/Tools/Splash.d

.work/details: $(COMMON) $(OBJ)/Linux/Renderer.o $(OBJ)/Tests/Details.o
	$(CXX) $^ -o $@ $(LIBS)
.work/flight: $(COMMON) $(OBJ)/Tests/Flight.o
	$(CXX) $^ -o $@

.work/sound-test: $(COMMON) $(OBJ)/Tests/Sound.o
	$(CXX) $^ -o $@

.work/streets: $(COMMON) $(OBJ)/Tests/Streets.o
	$(CXX) $^ -o $@

.work/objects: $(COMMON) $(OBJ)/Tests/Objects.o
	$(CXX) $^ -o $@

.PHONY: trailer
.work/trailer: $(COMMON) $(OBJ)/Linux/Renderer.o $(OBJ)/Tests/Trailer.o
	$(CXX) $^ -o $@ $(LIBS)
trailer:
	python3 Tools/trailer.py

.work/companion: $(COMMON) $(OBJ)/Tests/Companion.o
	$(CXX) $^ -o $@

.work/roadcheck: $(OBJ)/$(CORE)/Islands.o $(OBJ)/$(CORE)/DistrictGround.o $(OBJ)/Tools/roadcheck.o
	$(CXX) $^ -o $@ -pthread
.work/boulevard-test: $(COMMON) $(OBJ)/Tests/Boulevard.o
	$(CXX) $^ -o $@

# Offline baking only. Both game binaries read the finished data.
UE_ENGINE ?= $(HOME)/.local/opt/UE_5.6.1/Engine
STB_DIR ?= $(UE_ENGINE)/Source/ThirdParty/astcenc/5.0.1/Source/ThirdParty
$(OBJ)/Tools/MaryahSky.o: CPPFLAGS += -isystem "$(STB_DIR)"
.work/maryah-sky: $(COMMON) $(OBJ)/Linux/Renderer.o $(OBJ)/Tools/MaryahSky.o
	$(CXX) $^ -o $@ $(LIBS)
-include $(OBJ)/Tools/MaryahSky.d

EMBREE_DIR ?= $(UE_ENGINE)/Source/ThirdParty/Intel/Embree/Deploy/embree-4.3.3
$(OBJ)/Tools/MaryahLight.o: CPPFLAGS += -fopenmp -isystem "$(EMBREE_DIR)/include"
.work/maryah-light: $(COMMON) $(OBJ)/Linux/Renderer.o $(OBJ)/Tools/MaryahLight.o
	$(CXX) $^ -o $@ $(LIBS) -fopenmp -L"$(UE_ENGINE)/Binaries/Linux" -Wl,-rpath,"$(UE_ENGINE)/Binaries/Linux" -lembree4
-include $(OBJ)/Tools/MaryahLight.d

ISPC_PATH ?= $(UE_ENGINE)/Binaries/ThirdParty/Intel/ISPCTexComp/Linux64-Release
ISPC_LIBCXX ?= $(UE_ENGINE)/Source/ThirdParty/Unix/LibCxx/lib/Unix/x86_64-unknown-linux-gnu
$(OBJ)/Tools/MaryahBC.o: CPPFLAGS += -fopenmp -isystem "$(STB_DIR)" -isystem "$(UE_ENGINE)/Source/ThirdParty/Intel/ISPCTexComp/ISPCTextureCompressor-14d998c/ispc_texcomp"
.work/maryah-bc: $(OBJ)/Tools/MaryahBC.o
	$(CXX) $^ -o $@ -l:libz.so.1 -fopenmp -L"$(ISPC_PATH)" -Wl,-rpath,"$(ISPC_PATH)" -lispc_texcomp "$(ISPC_LIBCXX)/libc++.a" "$(ISPC_LIBCXX)/libc++abi.a"
-include $(OBJ)/Tools/MaryahBC.d
.work/maryah-probe: $(COMMON) $(OBJ)/Linux/Renderer.o $(OBJ)/Tools/MaryahProbe.o
	$(CXX) $^ -o $@ $(LIBS)
-include $(OBJ)/Tools/MaryahProbe.d
