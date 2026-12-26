# Order book (C++) - starter project

You implement the engine; the tests, build, runner, workload generator and benchmark harness are provided.
Follow the PDF guide week by week.

## Build and run (Linux / WSL / macOS)
    cmake -S . -B build                      # first time downloads GoogleTest (needs internet)
    cmake --build build -j
    ctest --test-dir build --output-on-failure
    ./build/runner < examples/session1.txt   # play with your engine
    ./build/bench_latency 1000000            # Week 3

Useful variants:
    cmake -S . -B build-asan -DOB_SANITIZE=ON       # AddressSanitizer + UBSan (Week 2)
    cmake -S . -B build -DOB_GBENCH=ON              # also build the Google Benchmark target
    ./build/tests_basic --gtest_filter='Match.*'    # run only some tests

## Where things are
    include/ob/types.hpp         shared types (do not edit)
    include/ob/order_book.hpp    the rules + API + YOUR data members      <- Week 1
    src/order_book.cpp           YOUR implementation (stubs at first)      <- Week 1
    include/ob/reference_book.hpp, src/reference_book.cpp   brute-force oracle    <- Week 2
    include/ob/workload.hpp      random order generator (read it, do not edit)
    tests/test_basic.cpp         36 unit tests = the specification
    tests/test_reference.cpp     Week 2: sanity tests for YOUR ReferenceBook (9 tests)
    tests/test_fuzz.cpp          differential fuzz test (OrderBook vs ReferenceBook)
    tests/test_fast.cpp          Week 3: OrderBook vs FastOrderBook (enabled automatically)
    bench/                       benchmark harnesses
    tools/runner.cpp             command-line playground

At the very start about 30 of the 36 tests FAIL: that is expected. Your job is to turn them green.
