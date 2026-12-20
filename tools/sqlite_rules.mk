# Run the upstream SQLite 3.47.2 test suite against the optimized engine.
# Use with its configured Makefile in a separate build directory. See README.md.
STOGIR_ROOT := $(abspath $(dir $(lastword $(MAKEFILE_LIST)))/..)
STOGIR_CC ?= $(STOGIR_ROOT)/out/bin/stogir-cc
STOGIR_JOBS ?= 3
STOGIR_INDEX_RULES ?= $(STOGIR_ROOT)/../coil-stogir-declarative/policies/sqlite-index.rules

# Use exactly the feature switches from SQLite's testfixture recipe. Only
# the engine changes compiler. Keep the Tcl extension and tests on the host.
stogir_test_flags = -DSQLITE_NO_SYNC=1 $(TEMP_STORE) $(TESTFIXTURE_FLAGS)
stogir_engine = $(STOGIR_CC) -O2 $(filter -D% -U% -I%,$(TCC)) $(stogir_test_flags)
stogir_support = $(filter-out sqlite3.c,$(TESTFIXTURE_SRC))
stogir_train = select1 insert sort where join
stogir_profiles = $(addsuffix .stogirprof,$(stogir_train))

.PHONY: check-stogir-rules check-stogir-index
check-stogir-index: sqlite3.c sqlite3.h
	$(STOGIR_CC) -O2 -DSQLITE_THREADSAFE=0 -DSQLITE_OMIT_LOAD_EXTENSION \
	  -frules="$(STOGIR_INDEX_RULES)" -fexplain-rules -c sqlite3.c -o stogir-index.o \
	  2>stogir-index.log || { tail -30 stogir-index.log; exit 1; }
	grep -F 'guarded vdbeRecordCompareInt and vdbeRecordCompareString' stogir-index.log
	$(CC) -O2 -I. $(STOGIR_ROOT)/tests/policy/sqlite_collation.c stogir-index.o -lm -o stogir-index
	./stogir-index

check-stogir-rules: check-stogir-index has_tclconfig has_tclsh85 sqlite3 sqlite3.c $(TESTFIXTURE_SRC)
	@test "$(USE_AMALGAMATION)" = 1 || { echo "Enable the SQLite amalgamation" >&2; exit 1; }
	$(stogir_engine) -fprofile-generate -c sqlite3.c -o stogir-train.o
	$(TCC) $(stogir_test_flags) $(stogir_support) stogir-train.o \
	  $(STOGIR_ROOT)/runtime/profile.c -pthread $(LIBTCL) $(TLIBS) -o testfixture-train
	@set -e; for name in $(stogir_train); do \
	  STOGIR_PROFILE_FILE=$$name.stogirprof ./testfixture-train \
	    $(TOP)/test/$$name.test --testdir=train-$$name >train-$$name.log \
	    || { tail -30 train-$$name.log; exit 1; }; \
	  grep 'errors out of' train-$$name.log; \
	done
	$(stogir_engine) $(addprefix -fprofile-use=,$(stogir_profiles)) -fexplain-rules \
	  -c sqlite3.c -o stogir-use.o 2>stogir-decisions.log || { tail -30 stogir-decisions.log; exit 1; }
	$(TCC) $(stogir_test_flags) $(stogir_support) stogir-use.o $(LIBTCL) $(TLIBS) -o testfixture-stogir
	./testfixture-stogir $(TOP)/test/testrunner.tcl --jobs $(STOGIR_JOBS) quick
