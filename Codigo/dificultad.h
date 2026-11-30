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

    // Derrumbe del templo
    double intervaloRocas;          // s entre rocas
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
    //        frec  rocas daño escape  vida daño esquiva intervalo
    switch (dificultad)
    {
    case Dificultad::Facil:   return {0.3, 2.5, 10, 30.0, 100, 10, 0.20, 2.5};
    case Dificultad::Normal:  return {0.5, 1.6, 15, 20.0, 150, 18, 0.45, 1.8};
    case Dificultad::Dificil: return {0.8, 0.9, 20, 15.0, 200, 25, 0.70, 1.2};
    }
    return {0.5, 1.6, 15, 20.0, 150, 18, 0.45, 1.8};
}

#endif // DIFICULTAD_H
