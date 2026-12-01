add_library(cgm
    include/cgm/cgm.h
    include/cgm/reader.h
    reader.cpp
  reader_numeric.h
    raster.h
    include/cgm/builder.h
    include/cgm/mows.h
    binary.h
    binary.cpp
    clear_text.h
    clear_text.cpp
    impl.h
    impl.cpp
    cgm.cpp
    io.cpp
    gkscore.h
    gkscore.cpp
    gksws.h
    gksws.cpp
    stream.h
    stream.cpp
    ../ReadMe.md
    )
target_include_directories(cgm PUBLIC include)
target_include_directories(cgm PRIVATE .)
target_compile_features(cgm PUBLIC cxx_std_17)

if(MSVC)
    # Debug builds of reader.cpp can exceed the default COFF section limit.
    target_compile_options(cgm PRIVATE /bigobj)
endif()

source_group("Public Headers" FILES include/cgm/cgm.h include/cgm/builder.h)
