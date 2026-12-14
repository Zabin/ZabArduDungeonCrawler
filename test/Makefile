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
	rm -f host_test sim_bin balance_bin mc mc_check

# Balance table (hits to kill and to die by depth and build) and a
# generator Monte Carlo, from the real game code.
BAL_SRC = $(G)/dungeon.cpp $(G)/game.cpp $(G)/hero.cpp $(G)/enemies.cpp $(G)/boss.cpp stub_feedback.cpp balance.cpp

balance_bin: $(BAL_SRC) $(G)/*.h
	$(CXX) $(CXXFLAGS) $(BAL_SRC) -o $@

balance: balance_bin
	./balance_bin

# Runs the whole sketch against the Arduboy2 mock and saves screenshots.
ARDUBOY_SRC = $(G)/dungeon.cpp $(G)/game.cpp $(G)/hero.cpp $(G)/enemies.cpp $(G)/boss.cpp $(G)/feedback.cpp $(G)/render.cpp \
      $(G)/text.cpp $(G)/save.cpp sim.cpp

sim_bin: $(ARDUBOY_SRC) $(G)/*.h $(G)/*.ino mock/*.h
	$(CXX) $(CXXFLAGS) -Imock $(ARDUBOY_SRC) -o $@

sim: sim_bin
	mkdir -p shots && rm -f shots/*.p?m shots/*.png
	cd .. && ./test/sim_bin
	python3 ../tools/pgm_to_png.py shots

# Monte Carlo playtest (test/montecarlo.cpp): bots play seeded runs through
# the real game code. tools/mc_run.sh runs the experiments.
MC_SRC = $(G)/dungeon.cpp $(G)/game.cpp $(G)/hero.cpp $(G)/enemies.cpp $(G)/boss.cpp stub_feedback.cpp montecarlo.cpp

mc: $(MC_SRC) $(G)/*.h
	$(CXX) -std=c++11 -O2 -Wall -Wextra $(MC_FLAGS) $(MC_SRC) -o $@

# The same with the sanitizers, on a few runs.
mc_check: $(MC_SRC) $(G)/*.h
	$(CXX) $(CXXFLAGS) $(MC_SRC) -o $@
	./mc_check --runs 6 --bot novice --max-depth 4 > /dev/null
	./mc_check --runs 3 --bot expert --build str --rush --max-depth 4 > /dev/null

.PHONY: run sim clean balance mc_check
