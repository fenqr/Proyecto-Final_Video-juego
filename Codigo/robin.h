#ifndef ROBIN_H
#define ROBIN_H

#include "personaje.h"

#include <QPointF>
#include <array>

enum class Direccion
{
    Arriba,
    Abajo,
    Izquierda,
    Derecha
};

enum class EstadoRobin
{
    Normal,
    Atacando,
    Especial,
    Herida,
    Derrotada
};

class Robin : public Personaje
{
public:
    Robin();
    ~Robin() override = default;

    void establecerIntencionMovimiento(int ejeX, int ejeY);
    void detener();

    void actualizar(double dt) override;

    Direccion obtenerOrientacion() const;
    QPointF obtenerVectorOrientacion() const;
    bool estaEnMovimiento() const;

    double obtenerEnergia() const;
    double obtenerEnergiaMaxima() const;
    bool consumirEnergia(double cantidad);
    void reducirEnergia(double cantidad);

    bool puedeActuar() const;
    bool iniciarAtaque();
    void iniciarEspecial();
    bool especialEnEnfriamiento() const;
    double obtenerEnfriamientoEspecial() const;

    void recibirGolpe(int danio, bool ignorarInvulnerabilidad = false);
    bool esInvulnerable() const;
    EstadoRobin obtenerEstado() const;
    bool animacionDerrotaTerminada() const;

    void reaparecer(const QPointF &posicionInicial);

    void activarModoLateral();
    bool enModoLateral() const;

    void establecerIntencionLateral(int ejeX);
    void aplicarGravedad(double dt);
    bool saltar();
    void aterrizar();
    void dejarSuelo();
    void golpearTecho();
    bool estaEnSuelo() const;
    void reiniciarFisicaLateral();

private:
    void cargarAnimaciones();
    void calcularVelocidad();
    void actualizarOrientacion();
    void seleccionarAnimacion();
    void cambiarEstado(EstadoRobin nuevo);
    double duracion(const Animacion &animacion) const;

    int ejeX;
    int ejeY;
    Direccion orientacion;

    double energia;
    double energiaMaxima;

    EstadoRobin estado;
    double tiempoEstado;
    double enfriamientoAtaque;
    double enfriamientoEspecial;
    double tiempoDesdeConsumo;
    double tiempoInvulnerable;

    Animacion reposoAbajo;
    Animacion reposoArriba;
    Animacion reposoLado;
    Animacion caminarAbajo;
    Animacion caminarLado;
    Animacion caminarArriba;

    Animacion ataqueLado;
    Animacion ataqueFrente;
    Animacion ataqueEspalda;
    Animacion especial;
    Animacion herida;
    Animacion derrota;

    void seleccionarAnimacionLateral();

    bool modoLateral;
    bool enSuelo;
    bool saltoUsado;
    double tiempoEnAire;
    double tiempoDesdeAterrizaje;
    Animacion reposoLateral;
    Animacion correrLateral;
    std::array<Animacion, 6> posesSalto;
    Animacion ataqueLateral;
    Animacion especialLateral;
    Animacion heridaLateral;
    Animacion derrotaLateral;

    const Animacion &animacionAtaqueActual() const;
    const Animacion &animacionEspecialActual() const;
    const Animacion &animacionHeridaActual() const;
    const Animacion &animacionDerrotaActual() const;
    void detenerAccion();
};

#endif
