#ifndef DIFICULTAD_H
#define DIFICULTAD_H

// Dificultad elegida al iniciar la partida. No cambia durante el juego
// (no hay dificultad adaptativa).
enum class Dificultad
{
    Facil,
    Normal,
    Dificil
};

// Todos los parámetros que dependen de la dificultad en el nivel 2, en un
// solo lugar. (El nivel 1 conserva su tabla aprobada en
// Guardian::configuracionNivel1.) Las capacidades físicas de Robin no
// dependen de la dificultad.
struct ParametrosDificultad
{
    // Plataformas móviles: desplazamiento = A · sin(2π·f·t + fase)
    double frecuenciaPlataformas;   // Hz

    // Derrumbe del templo: las rocas caen en oleadas
    double intervaloOleada;         // s entre oleadas
    int rocasMinimas;               // rocas por oleada (mínimo y máximo)
    int rocasMaximas;
    int danioRoca;
    double tiempoEscape;            // s para llegar a fin_derrumbe

    // Guardián final
    int vidaGuardian;
    int danioGuardian;
    double esquivaGuardian;         // probabilidad base (0..1)
    double intervaloAtaqueGuardian; // s entre ataques
};

// Tabla única: Fácil / Normal / Difícil.
inline ParametrosDificultad parametrosDificultad(Dificultad dificultad)
{
    //        frec  oleada min max daño escape  vida daño esquiva intervalo
    switch (dificultad)
    {
    case Dificultad::Facil:   return {0.3, 1.8, 1, 2, 10, 30.0, 100, 10, 0.20, 2.5};
    case Dificultad::Normal:  return {0.5, 1.2, 2, 3, 15, 20.0, 150, 18, 0.45, 1.8};
    case Dificultad::Dificil: return {0.8, 0.8, 3, 4, 20, 15.0, 200, 25, 0.70, 1.2};
    }
    return {0.5, 1.2, 2, 3, 15, 20.0, 150, 18, 0.45, 1.8};
}

// Nombre para mostrar (HUD, título de la ventana, selector).
inline const char *etiquetaDificultad(Dificultad dificultad)
{
    switch (dificultad)
    {
    case Dificultad::Facil:   return "Fácil";
    case Dificultad::Normal:  return "Normal";
    case Dificultad::Dificil: return "Difícil";
    }
    return "Normal";
}

#endif // DIFICULTAD_H
