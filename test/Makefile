# Builds the pure game logic for the desktop and runs the tests.
#   make -C test
G = ../Emberdeep
SRC = $(G)/dungeon.cpp $(G)/game.cpp $(G)/hero.cpp $(G)/enemies.cpp $(G)/boss.cpp stub_feedback.cpp host_test.cpp
CXXFLAGS = -std=c++11 -O1 -g -Wall -Wextra -fsanitize=address,undefined -fno-sanitize-recover=all

run: host_test
	./host_test

host_test: $(SRC) $(G)/*.h
	$(CXX) $(CXXFLAGS) $(SRC) -o $@

clean:
	rm -f host_test sim_bin balance_bin

# Balance table (hits to kill and to die by depth and build) and a
# generator Monte Carlo, from the real game code.
BAL_SRC = $(G)/dungeon.cpp $(G)/game.cpp $(G)/hero.cpp $(G)/enemies.cpp $(G)/boss.cpp stub_feedback.cpp balance.cpp

balance_bin: $(BAL_SRC) $(G)/*.h
	$(CXX) $(CXXFLAGS) $(BAL_SRC) -o $@

balance: balance_bin
	./balance_bin

# Runs the whole sketch against the Arduboy2 mock and saves screenshots.
ARDUBOY_SRC = $(G)/dungeon.cpp $(G)/game.cpp $(G)/hero.cpp $(G)/enemies.cpp $(G)/boss.cpp $(G)/feedback.cpp $(G)/render.cpp \
      $(G)/save.cpp sim.cpp

sim_bin: $(ARDUBOY_SRC) $(G)/*.h $(G)/*.ino mock/*.h
	$(CXX) $(CXXFLAGS) -Imock $(ARDUBOY_SRC) -o $@

sim: sim_bin
	mkdir -p shots && rm -f shots/*.p?m shots/*.png
	cd .. && ./test/sim_bin
	python3 ../tools/pgm_to_png.py shots

.PHONY: run sim clean balance
