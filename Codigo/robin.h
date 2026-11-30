#ifndef ROBIN_H
#define ROBIN_H

#include "personaje.h"

#include <QPointF>

// Orientación de Robin en la vista cenital.
enum class Direccion
{
    Arriba,
    Abajo,
    Izquierda,
    Derecha
};

// Qué está haciendo Robin. Mientras no esté en Normal, no puede moverse.
enum class EstadoRobin
{
    Normal,      // caminar o reposo
    Atacando,    // ataque básico (J)
    Especial,    // Hana Hana no Mi (K)
    Herida,      // retroceso breve al recibir un golpe
    Derrotada    // sin vida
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
    QPointF obtenerVectorOrientacion() const;   // (1,0), (-1,0), (0,1) o (0,-1)
    bool estaEnMovimiento() const;

    // Energía para Hana Hana no Mi: se recupera progresivamente.
    double obtenerEnergia() const;
    double obtenerEnergiaMaxima() const;
    bool consumirEnergia(double cantidad);   // false si no alcanza
    void reducirEnergia(double cantidad);    // penalización: nunca baja de 0

    // Combate
    bool puedeActuar() const;                // estado Normal
    bool iniciarAtaque();                    // false si aún está en enfriamiento
    void iniciarEspecial();                  // animación de Hana Hana + enfriamiento
    bool especialEnEnfriamiento() const;
    double obtenerEnfriamientoEspecial() const;   // segundos restantes
    // Daño con retroceso e invulnerabilidad breve. Las penalizaciones del
    // acertijo pasan ignorarInvulnerabilidad = true para aplicarse siempre.
    void recibirGolpe(int danio, bool ignorarInvulnerabilidad = false);
    bool esInvulnerable() const;
    EstadoRobin obtenerEstado() const;
    bool animacionDerrotaTerminada() const;

    // Vuelve a empezar con vida y energía completas (tras ser derrotada).
    void reaparecer(const QPointF &posicionInicial);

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
    double tiempoEstado;          // segundos en el estado actual
    double enfriamientoAtaque;    // segundos hasta poder atacar otra vez
    double enfriamientoEspecial;  // segundos hasta poder usar Hana Hana otra vez
    double tiempoDesdeConsumo;    // la energía se regenera tras un retraso
    double tiempoInvulnerable;    // segundos de invulnerabilidad restantes

    // Fotogramas precargados del nivel 1. Los perfiles miran a la derecha;
    // para la izquierda se reflejan en tiempo de dibujo.
    Animacion reposoAbajo;
    Animacion reposoArriba;
    Animacion reposoLado;
    Animacion caminarAbajo;
    Animacion caminarLado;
    Animacion caminarArriba;

    Animacion ataqueLado;    // golpe de perfil (derecha; reflejado = izquierda)
    Animacion ataqueFrente;  // golpe de frente (abajo)
    Animacion ataqueEspalda; // de espaldas (arriba)
    Animacion especial;      // Hana Hana no Mi
    Animacion herida;
    Animacion derrota;
};

#endif // ROBIN_H
