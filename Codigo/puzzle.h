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

// Lógica de los acertijos. No conoce gráficos ni teclas.
//  - Nivel 1 (secuencia): registrar() comprueba el orden de los pilares.
//  - Nivel 2 (asociación): asociar() comprueba qué símbolo corresponde a
//    cada pieza arqueológica. Se resuelve al asociar las tres piezas.
class Puzzle
{
public:
    explicit Puzzle(const std::array<Simbolo, 3> &solucion);

    ResultadoPuzzle registrar(Simbolo simbolo);
    void reiniciar();   // secuencia vacía y acertijo sin resolver

    bool estaResuelto() const;
    int obtenerProgreso() const;   // cuántos símbolos correctos lleva

    // ---- Asociación (nivel 2) -----------------------------------------------
    // simboloDePieza[i] es la respuesta correcta de la pieza i.
    void configurarAsociaciones(const std::array<Simbolo, 3> &simboloDePieza);
    // Correcto, Incorrecto (se puede reintentar), Completado (era la última),
    // Repetido (esa pieza ya estaba asociada) o YaResuelto.
    ResultadoPuzzle asociar(int pieza, Simbolo simbolo);
    bool piezaAsociada(int pieza) const;

private:
    std::array<Simbolo, 3> solucion;   // tamaño fijo: siempre tres pilares
    std::vector<Simbolo> secuencia;    // crece a medida que el jugador acierta
    bool resuelto;

    std::array<Simbolo, 3> simboloDePieza;   // respuestas del acertijo de asociación
    std::array<bool, 3> asociadas;           // piezas ya resueltas
};

#endif // PUZZLE_H
