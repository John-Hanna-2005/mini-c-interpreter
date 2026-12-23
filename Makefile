CXX ?= g++
CXXFLAGS ?= -O2 -g
FLAGS = -std=c++17 -Wall -Wextra -Wpedantic -MMD -MP
BUILD ?= build
OBJECTS = $(patsubst src/%.cpp,$(BUILD)/%.o,$(wildcard src/*.cpp))

$(BUILD)/mcl: $(OBJECTS)
	$(CXX) $(CXXFLAGS) $(LDFLAGS) $^ -o $@

$(BUILD)/%.o: src/%.cpp | $(BUILD)
	$(CXX) $(FLAGS) $(CXXFLAGS) -c $< -o $@

$(BUILD):
	mkdir -p $@

test: $(BUILD)/mcl
	tests/run.sh $(BUILD)/mcl

# Same tests with memory and undefined behavior checks.
sanitize:
	$(MAKE) test BUILD=build/sanitize \
		CXXFLAGS="-O1 -g -fsanitize=address,undefined -fno-sanitize-recover=all"

clean:
	rm -rf build

.PHONY: test sanitize clean
-include $(OBJECTS:.o=.d)
