cmake_minimum_required(VERSION 3.19)
project(Proyectofinal LANGUAGES CXX)

find_package(Qt6 6.5 REQUIRED COMPONENTS Core Widgets Multimedia)

qt_standard_project_setup()
set(CMAKE_AUTORCC ON)

# recursos.qrc pesa >100 MB: compilarlo como "big resource" evita que g++ se quede sin memoria
set_source_files_properties(recursos.qrc PROPERTIES SKIP_AUTORCC ON)
qt_add_big_resources(RECURSOS_GRANDES recursos.qrc)

qt_add_executable(Proyectofinal
    WIN32 MACOSX_BUNDLE
    main.cpp
    juego.cpp
    juego.h
    personaje.cpp
    personaje.h
    robin.cpp
    robin.h
    nivel.cpp
    nivel.h
    nivel1.cpp
    nivel1.h
    nivel2.cpp
    nivel2.h
    plataforma.cpp
    plataforma.h
    roca.cpp
    roca.h
    dificultad.h
    cinematicafinal.cpp
    cinematicafinal.h
    cinematicaintro.cpp
    cinematicaintro.h
    interfazmenu.cpp
    interfazmenu.h
    gestoraudio.cpp
    gestoraudio.h
    pilar.cpp
    pilar.h
    puzzle.cpp
    puzzle.h
    guardian.cpp
    guardian.h
    ${RECURSOS_GRANDES}
)

# En Release se eliminan los símbolos de depuración para reducir el ejecutable
if(MINGW)
    target_link_options(Proyectofinal PRIVATE $<$<CONFIG:Release>:-s>)
endif()

target_link_libraries(Proyectofinal
    PRIVATE
        Qt::Core
        Qt::Widgets
        Qt::Multimedia
)

install(TARGETS Proyectofinal
    BUNDLE  DESTINATION .
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
    LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
)

qt_generate_deploy_app_script(
    TARGET Proyectofinal
    OUTPUT_SCRIPT deploy_script
    NO_UNSUPPORTED_PLATFORM_ERROR
)
install(SCRIPT ${deploy_script})
