#include "puzzle.h"

#include <algorithm>

Puzzle::Puzzle(const std::array<Simbolo, 3> &solucion)
    : solucion(solucion),
      resuelto(false),
      simboloDePieza(solucion),
      asociadas{false, false, false}
{
}

ResultadoPuzzle Puzzle::registrar(Simbolo simbolo)
{
    if (resuelto)
        return ResultadoPuzzle::YaResuelto;

    if (std::find(secuencia.begin(), secuencia.end(), simbolo) != secuencia.end())
        return ResultadoPuzzle::Repetido;

    if (solucion[secuencia.size()] != simbolo)
    {
        reiniciar();
        return ResultadoPuzzle::Incorrecto;
    }

    secuencia.push_back(simbolo);

    if (secuencia.size() == solucion.size())
    {
        resuelto = true;
        return ResultadoPuzzle::Completado;
    }
    return ResultadoPuzzle::Correcto;
}

void Puzzle::reiniciar()
{
    secuencia.clear();
    resuelto = false;
    asociadas.fill(false);
}

bool Puzzle::estaResuelto() const
{
    return resuelto;
}

int Puzzle::obtenerProgreso() const
{
    return int(secuencia.size());
}

void Puzzle::configurarAsociaciones(const std::array<Simbolo, 3> &respuestas)
{
    simboloDePieza = respuestas;
    reiniciar();
}

ResultadoPuzzle Puzzle::asociar(int pieza, Simbolo simbolo)
{
    if (resuelto)
        return ResultadoPuzzle::YaResuelto;
    if (pieza < 0 || pieza >= int(asociadas.size()) || asociadas[std::size_t(pieza)])
        return ResultadoPuzzle::Repetido;
    if (simboloDePieza[std::size_t(pieza)] != simbolo)
        return ResultadoPuzzle::Incorrecto;

    asociadas[std::size_t(pieza)] = true;
    for (bool asociada : asociadas)
        if (!asociada)
            return ResultadoPuzzle::Correcto;

    resuelto = true;
    return ResultadoPuzzle::Completado;
}

bool Puzzle::piezaAsociada(int pieza) const
{
    return pieza >= 0 && pieza < int(asociadas.size()) && asociadas[std::size_t(pieza)];
}
