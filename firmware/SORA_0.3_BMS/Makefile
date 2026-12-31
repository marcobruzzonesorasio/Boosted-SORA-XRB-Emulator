CXX      := clang++
CXXFLAGS := -std=c++17 -O2 -Wall -Wextra -Werror -Isrc -Isim

CORE_SRCS := src/bq76952_driver.cpp src/boosted_xrb_can.cpp src/sora03_bms_app.cpp
SIM_SRCS  := sim/virtual_bq76952.cpp sim/virtual_boosted_esc.cpp sim/sim_main.cpp
TARGET    := build/sora03_sil_bench

.PHONY: all test clean

all: $(TARGET)

$(TARGET): $(CORE_SRCS) $(SIM_SRCS) src/*.h sim/*.h
	@mkdir -p build
	$(CXX) $(CXXFLAGS) $(CORE_SRCS) $(SIM_SRCS) -o $(TARGET)

test: $(TARGET)
	./$(TARGET)

clean:
	rm -rf build
