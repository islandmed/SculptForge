# 12-20, the owner's laptop: the four experimental Performance settings (Keep Strokes Editable, Background Preview, Fast Upload, Fast
# Big Brushes) all on, the benchmark run again on a dense scene, and the app vanished. This runs the benchmark (proof mode, the same
# loop and input path Help > Benchmark uses) with all four forced on over two sizes (reduced for CI: 0.3M and 1.5M triangles, one
# second a stroke) and needs a clean exit, the closing line in the log (a vanished app leaves none) and a result for each size.
# cmake -DAPP=<sculptforge> -DDIR=<scratch folder> -P bench_all_flags.cmake
file(REMOVE_RECURSE "${DIR}")
file(MAKE_DIRECTORY "${DIR}")
set(ENV{SF_KEEP_EDITABLE} 1)
set(ENV{SF_BG_GHOST} 1)
set(ENV{SF_PERSISTENT_UPLOAD} 1)
set(ENV{SF_ADAPTIVE_DABS} 1)
set(ENV{SF_NO_UPDATE_CHECK} 1)
execute_process(COMMAND "${APP}" --benchmark --benchmark-sizes 0.3,1.5 --benchmark-seconds 1 --benchmark-no-video
                        --benchmark-out "${DIR}/result.json" --log-dir "${DIR}"
                RESULT_VARIABLE rc OUTPUT_VARIABLE out ERROR_VARIABLE err TIMEOUT 300)
if(NOT rc EQUAL 0)
  message(FATAL_ERROR "the benchmark with all four settings on exited with ${rc}:\n${out}\n${err}")
endif()
file(READ "${DIR}/sculptforge.log" log)
if(NOT log MATCHES "SculptForge closed normally")
  message(FATAL_ERROR "the log has no closing line:\n${log}")
endif()
file(READ "${DIR}/result.json" json)
string(REGEX MATCHALL "\"triangles\"" sizes "${json}")
list(LENGTH sizes n)
if(n LESS 2)
  message(FATAL_ERROR "expected a result for each size, got ${n}:\n${json}")
endif()
message(STATUS "benchmark with all four settings on: ${n} sizes, closed normally")
