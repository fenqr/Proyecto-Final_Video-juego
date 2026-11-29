#ifndef ROBIN_H
#define ROBIN_H

#include "personaje.h"

// Orientación de Robin en la vista cenital.
enum class Direccion
{
    Arriba,
    Abajo,
    Izquierda,
    Derecha
};

// Protagonista controlada por el jugador.
class Robin : public Personaje
{
public:
    Robin();
    ~Robin() override = default;

    // Recibe la intención de movimiento: cada eje vale -1, 0 o 1.
    void establecerIntencionMovimiento(int ejeX, int ejeY);
    void detener();

    void actualizar(double dt) override;

    Direccion obtenerOrientacion() const;
    bool estaEnMovimiento() const;

    // Energía para Hana Hana no Mi (la lógica se implementará más adelante)
    double obtenerEnergia() const;
    double obtenerEnergiaMaxima() const;

private:
    void cargarAnimaciones();
    void calcularVelocidad();
    void actualizarOrientacion();
    void seleccionarAnimacion();

    int ejeX;
    int ejeY;
    Direccion orientacion;

    double energia;
    double energiaMaxima;

    // Fotogramas precargados del nivel 1. Los perfiles miran a la derecha;
    // para la izquierda se reflejan en tiempo de dibujo.
    Animacion reposoAbajo;
    Animacion reposoArriba;
    Animacion reposoLado;
    Animacion caminarAbajo;
    Animacion caminarLado;
    Animacion caminarArriba;
};

#endif // ROBIN_H
