#include "puzzle.h"

#include <algorithm>

Puzzle::Puzzle(const std::array<Simbolo, 3> &solucion)
    : solucion(solucion),
      resuelto(false)
{
}

ResultadoPuzzle Puzzle::registrar(Simbolo simbolo)
{
    if (resuelto)
        return ResultadoPuzzle::YaResuelto;

    // Un pilar ya encendido no cuenta dos veces.
    if (std::find(secuencia.begin(), secuencia.end(), simbolo) != secuencia.end())
        return ResultadoPuzzle::Repetido;

    // ¿Es el símbolo que corresponde en esta posición?
    if (solucion[secuencia.size()] != simbolo)
    {
        reiniciar();   // el acertijo aún no estaba resuelto: vuelve a empezar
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
    // Vuelve al estado inicial: sin pilares activados y sin resolver.
    secuencia.clear();
    resuelto = false;
}

bool Puzzle::estaResuelto() const
{
    return resuelto;
}

int Puzzle::obtenerProgreso() const
{
    return int(secuencia.size());
}
