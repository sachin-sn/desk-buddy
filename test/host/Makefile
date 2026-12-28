# Host-side tests for the pure logic in src/ (no board, no Arduino).
# Built as C++11 on purpose: that is what the ESP32 Arduino core 2.x compiles with.
CXX      ?= g++
CXXFLAGS ?= -std=gnu++11 -Wall -Wextra -Wno-unused-function -O1 -I../../src
OUT      := out

TESTS := test_countdown test_agenda test_keycombo test_eyes test_default_layout test_logring test_weather test_weathericon test_wifilist test_faces test_notes test_bleproto test_passkey test_link test_timeset

.PHONY: all test render clean
all: test

$(OUT):
	mkdir -p $(OUT)

$(OUT)/%: %.cpp $(wildcard ../../src/*.h) | $(OUT)
	$(CXX) $(CXXFLAGS) -o $@ $< $(LDLIBS)

# needs the mbedTLS headers and library (apt install libmbedtls-dev, brew install mbedtls)
$(OUT)/test_passkey $(OUT)/test_link: LDLIBS = -lmbedcrypto

test: $(addprefix $(OUT)/,$(TESTS))
	@for t in $(TESTS); do echo "== $$t"; ./$(OUT)/$$t || exit 1; done
	@echo "ALL HOST TESTS PASSED"

render: $(OUT)/render_eyes $(OUT)/render_weather
	./$(OUT)/render_eyes $(OUT)
	python3 -I make_sheet.py $(OUT)
	./$(OUT)/render_weather $(OUT)
	python3 -I make_weather_sheet.py $(OUT)

clean:
	rm -rf $(OUT)
