#include "robin.h"

#include <QtMath>

namespace
{
// Valores del bloque 1. Vida y energía son provisionales (pendientes de balance).
constexpr int VIDA_INICIAL = 100;
constexpr double RAPIDEZ_INICIAL = 150.0;      // px/s
constexpr double ENERGIA_MAXIMA = 100.0;
constexpr double ALTURA_SPRITE = 96.0;         // px en la escena

// Fotograma provisional de reposo del nivel 1 (orientación aún no verificada).
const char *const RUTA_REPOSO = ":/recursos/nivel1/robin/reposo/f01_c01.png";
}

Robin::Robin()
    : Personaje(VIDA_INICIAL, RAPIDEZ_INICIAL),
      ejeX(0),
      ejeY(0),
      orientacion(Direccion::Abajo),
      energia(ENERGIA_MAXIMA),
      energiaMaxima(ENERGIA_MAXIMA)
{
    cargarSprite(RUTA_REPOSO, ALTURA_SPRITE);
}

void Robin::establecerIntencionMovimiento(int nuevoEjeX, int nuevoEjeY)
{
    // Se limita cada eje a -1, 0 o 1.
    ejeX = (nuevoEjeX > 0) - (nuevoEjeX < 0);
    ejeY = (nuevoEjeY > 0) - (nuevoEjeY < 0);

    calcularVelocidad();
    actualizarOrientacion();
}

void Robin::detener()
{
    ejeX = 0;
    ejeY = 0;
    velocidad = QPointF(0.0, 0.0);
}

void Robin::actualizar(double dt)
{
    desplazar(dt);
    sincronizarSprite();
}

Direccion Robin::obtenerOrientacion() const
{
    return orientacion;
}

bool Robin::estaEnMovimiento() const
{
    return ejeX != 0 || ejeY != 0;
}

double Robin::obtenerEnergia() const
{
    return energia;
}

double Robin::obtenerEnergiaMaxima() const
{
    return energiaMaxima;
}

void Robin::calcularVelocidad()
{
    if (ejeX == 0 && ejeY == 0)
    {
        velocidad = QPointF(0.0, 0.0);
        return;
    }

    // Normalización: en diagonal la rapidez sigue siendo 150 px/s.
    const double longitud = qSqrt(double(ejeX * ejeX + ejeY * ejeY));
    velocidad = QPointF(ejeX / longitud, ejeY / longitud) * rapidez;
}

void Robin::actualizarOrientacion()
{
    // Si está quieta conserva la última orientación.
    // En diagonal prevalece la dirección horizontal.
    if (ejeX > 0)
        orientacion = Direccion::Derecha;
    else if (ejeX < 0)
        orientacion = Direccion::Izquierda;
    else if (ejeY > 0)
        orientacion = Direccion::Abajo;
    else if (ejeY < 0)
        orientacion = Direccion::Arriba;
}
