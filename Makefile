CXX64 := x86_64-w64-mingw32-g++
RC64  := x86_64-w64-mingw32-windres
CXX32 := i686-w64-mingw32-g++

CXXFLAGS := -std=c++17 -O2 -Wall -Wextra -Wno-unused-parameter -DUNICODE -D_UNICODE -D_WIN32_WINNT=0x0A00
LDFLAGS  := -static -static-libgcc -static-libstdc++ -s

COMMON_SRC := src/common/store.cpp src/common/smbios_builder.cpp src/common/system_integration.cpp src/common/permanent.cpp
HOOK_SRC   := src/hook/minihook.cpp

DIST := dist/StarHide-2.1.0

.PHONY: all clean test dist-zip

all: $(DIST)/StarHide.exe \
     $(DIST)/spoofrun.exe \
     $(DIST)/spoofrunw.exe \
     $(DIST)/spoofrun32.exe \
     $(DIST)/spoofctl.exe \
     $(DIST)/spoofsvc.exe \
     $(DIST)/spoofinject.exe \
     $(DIST)/spoofinject32.exe \
     $(DIST)/spoofer64.dll \
     $(DIST)/spoofer32.dll \
     $(DIST)/probever.exe \
     $(DIST)/probever32.exe \
     $(DIST)/config/profiles.json \
     $(DIST)/config/devices.json

$(DIST):
	mkdir -p $(DIST)/config build

$(DIST)/config/profiles.json: config/profiles.json | $(DIST)
	cp $< $@

$(DIST)/config/devices.json: config/devices.json | $(DIST)
	cp $< $@

build/starhide_res.o: src/gui/starhide.rc src/gui/starhide.manifest | $(DIST)
	$(RC64) -I src/gui src/gui/starhide.rc -O coff -o $@

$(DIST)/StarHide.exe: src/gui/starhide_gui.cpp $(COMMON_SRC) build/starhide_res.o | $(DIST)
	$(CXX64) $(CXXFLAGS) -municode -mwindows $^ -o $@ $(LDFLAGS) -lcomctl32 -lcomdlg32 -lshell32 -ladvapi32 -lole32

$(DIST)/spoofrun.exe: src/tools/spoofrun.cpp $(COMMON_SRC) | $(DIST)
	$(CXX64) $(CXXFLAGS) -municode $^ -o $@ $(LDFLAGS) -lshell32 -ladvapi32

$(DIST)/spoofrunw.exe: src/tools/spoofrun.cpp $(COMMON_SRC) | $(DIST)
	$(CXX64) $(CXXFLAGS) -DSPOOFRUN_GUI -municode -mwindows $^ -o $@ $(LDFLAGS) -lshell32 -ladvapi32

$(DIST)/spoofrun32.exe: src/tools/spoofrun.cpp $(COMMON_SRC) | $(DIST)
	$(CXX32) $(CXXFLAGS) -municode $^ -o $@ $(LDFLAGS) -lshell32 -ladvapi32

$(DIST)/spoofctl.exe: src/tools/spoofctl.cpp $(COMMON_SRC) | $(DIST)
	$(CXX64) $(CXXFLAGS) -municode $^ -o $@ $(LDFLAGS) -ladvapi32

$(DIST)/spoofsvc.exe: src/tools/spoofsvc.cpp $(COMMON_SRC) | $(DIST)
	$(CXX64) $(CXXFLAGS) -municode $^ -o $@ $(LDFLAGS) -ladvapi32 -lpsapi

$(DIST)/spoofinject.exe: src/tools/spoofinject.cpp | $(DIST)
	$(CXX64) $(CXXFLAGS) -municode $^ -o $@ $(LDFLAGS) -ladvapi32

$(DIST)/spoofinject32.exe: src/tools/spoofinject.cpp | $(DIST)
	$(CXX32) $(CXXFLAGS) -municode $^ -o $@ $(LDFLAGS) -ladvapi32

$(DIST)/spoofer64.dll: src/dll/spoofer_dll.cpp src/common/store.cpp src/common/smbios_builder.cpp $(HOOK_SRC) | $(DIST)
	$(CXX64) $(CXXFLAGS) -shared $^ -o $@ $(LDFLAGS) -lntdll -liphlpapi -lole32 -loleaut32 -lsetupapi -lversion

$(DIST)/spoofer32.dll: src/dll/spoofer_dll.cpp src/common/store.cpp src/common/smbios_builder.cpp $(HOOK_SRC) | $(DIST)
	$(CXX32) $(CXXFLAGS) -shared $^ -o $@ $(LDFLAGS) -lntdll -liphlpapi -lole32 -loleaut32 -lsetupapi -lversion

$(DIST)/probever.exe: src/tools/probever.cpp src/common/store.cpp src/common/smbios_builder.cpp | $(DIST)
	$(CXX64) $(CXXFLAGS) -municode $^ -o $@ $(LDFLAGS) -liphlpapi -ladvapi32

$(DIST)/probever32.exe: src/tools/probever.cpp src/common/store.cpp src/common/smbios_builder.cpp | $(DIST)
	$(CXX32) $(CXXFLAGS) -municode $^ -o $@ $(LDFLAGS) -liphlpapi -ladvapi32

test:
	mkdir -p build
	g++ -std=c++17 -O2 -Wall -Wextra tests/test_core.cpp src/common/store.cpp src/common/smbios_builder.cpp src/common/permanent.cpp -o build/test_core
	./build/test_core

test-functional: all
	bash scripts/functional_test.sh

dist-zip: all
	mkdir -p dist
	cd dist && zip -r -q StarHide-2.1.0-portable.zip StarHide-2.1.0
	zip -r -q dist/StarHide-2.1.0-source.zip config installer scripts src tests Makefile README.md build.bat

clean:
	rm -rf build dist
