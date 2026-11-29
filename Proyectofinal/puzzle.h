#ifndef PUZZLE_H
#define PUZZLE_H

#include "pilar.h"

#include <array>
#include <vector>

// Resultado de intentar activar un pilar.
enum class ResultadoPuzzle
{
    Correcto,     // el símbolo es el siguiente de la secuencia
    Incorrecto,   // orden equivocado: la secuencia se reinicia
    Completado,   // se completó la secuencia
    Repetido,     // ese símbolo ya estaba activado
    YaResuelto    // el acertijo ya estaba resuelto
};

// Lógica del acertijo de los pilares: guarda la solución y la secuencia que
// el jugador lleva activada. No conoce gráficos ni teclas.
class Puzzle
{
public:
    explicit Puzzle(const std::array<Simbolo, 3> &solucion);

    ResultadoPuzzle registrar(Simbolo simbolo);
    void reiniciar();   // secuencia vacía y acertijo sin resolver

    bool estaResuelto() const;
    int obtenerProgreso() const;   // cuántos símbolos correctos lleva

private:
    std::array<Simbolo, 3> solucion;   // tamaño fijo: siempre tres pilares
    std::vector<Simbolo> secuencia;    // crece a medida que el jugador acierta
    bool resuelto;
};

#endif // PUZZLE_H
