#ifndef DIFICULTAD_H
#define DIFICULTAD_H

enum class Dificultad
{
    Facil,
    Normal,
    Dificil
};

struct ParametrosDificultad
{
    double frecuenciaPlataformas;

    double intervaloOleada;
    int rocasMinimas;
    int rocasMaximas;
    int danioRoca;
    double tiempoEscape;

    int vidaGuardian;
    int danioGuardian;
    double esquivaGuardian;
    double intervaloAtaqueGuardian;
};

inline ParametrosDificultad parametrosDificultad(Dificultad dificultad)
{
    switch (dificultad)
    {
    case Dificultad::Facil:   return {0.3, 1.8, 1, 2, 10, 30.0, 100, 10, 0.20, 2.5};
    case Dificultad::Normal:  return {0.5, 1.2, 2, 3, 15, 20.0, 150, 18, 0.45, 1.8};
    case Dificultad::Dificil: return {0.8, 0.8, 3, 4, 20, 15.0, 200, 25, 0.70, 1.2};
    }
    return {0.5, 1.2, 2, 3, 15, 20.0, 150, 18, 0.45, 1.8};
}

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

#endif
