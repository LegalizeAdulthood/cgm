find_package(Catch2 REQUIRED)
include(Catch)

add_executable(test-cgm
    main.cpp
    Binary.cpp
    ClearText.cpp
    Reader.cpp
    PictureReader.cpp
    ViewportWriter.cpp
    ViewportReader.cpp
    PictureWriter.cpp
    ColorWriter.cpp
    ColorReader.cpp
    DefaultsWriter.cpp
    DefaultsReader.cpp
    Builder.cpp
    Workstation.cpp
    AttributeWriter.cpp
    AttributeReader.cpp
    ExternalWriter.cpp
    ExternalReader.cpp
    ScopeWriter.cpp
    ScopeReader.cpp
    ShapeWriter.cpp
    ShapeReader.cpp
    RasterWriter.cpp
    RasterReader.cpp
    StringWriter.cpp
    ContinuedTextWriter.cpp
    TextReader.cpp
    TextGeometryReader.cpp
    ElementListReader.cpp
    ReaderFixture.h
    WriterFixture.h
    )
target_link_libraries(test-cgm PUBLIC cgm Catch2::Catch2)

if(MSVC)
    target_compile_options(test-cgm PRIVATE /bigobj)
endif()

catch_discover_tests(test-cgm)
add_custom_command(TARGET test-cgm POST_BUILD COMMAND test-cgm)
