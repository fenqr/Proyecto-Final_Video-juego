#ifndef PUZZLE_H
#define PUZZLE_H

#include "pilar.h"

#include <array>
#include <vector>

enum class ResultadoPuzzle
{
    Correcto,
    Incorrecto,
    Completado,
    Repetido,
    YaResuelto
};

class Puzzle
{
public:
    explicit Puzzle(const std::array<Simbolo, 3> &solucion);

    ResultadoPuzzle registrar(Simbolo simbolo);
    void reiniciar();

    bool estaResuelto() const;
    int obtenerProgreso() const;

    void configurarAsociaciones(const std::array<Simbolo, 3> &simboloDePieza);

    ResultadoPuzzle asociar(int pieza, Simbolo simbolo);
    bool piezaAsociada(int pieza) const;

private:
    std::array<Simbolo, 3> solucion;
    std::vector<Simbolo> secuencia;
    bool resuelto;

    std::array<Simbolo, 3> simboloDePieza;
    std::array<bool, 3> asociadas;
};

#endif
