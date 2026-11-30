#ifndef GUARDIAN_H
#define GUARDIAN_H

#include "dificultad.h"
#include "personaje.h"

#include <QPointF>
#include <QString>

// Parámetros del guardián según la dificultad y su forma.
struct ConfiguracionGuardian
{
    int vida;
    int danio;
    double probabilidadEsquiva;  // 0..1, probabilidad base al estar preparado
    double intervaloAtaque;      // s entre ataques
    double rapidez;              // px/s al perseguir
    double rangoDeteccion;       // px
    double rangoAtaque;          // px
};

enum class TipoAtaque
{
    Normal,    // J
    Especial   // K (Hana Hana no Mi)
};

// Decisiones posibles del agente.
enum class EstadoGuardian
{
    Patrullar,
    Perseguir,
    Atacar,
    Esquivar,
    Regresar,
    Herido,
    Derrotado
};

// Lo que el guardián percibe en cada actualización.
struct Percepcion
{
    double distancia = 1e9;            // a los pies de Robin
    QPointF direccionARobin;           // vector unitario
    bool robinDetectada = false;       // dentro del rango de detección
    bool robinEnRangoAtaque = false;
    bool robinVulnerable = false;      // viva y sin invulnerabilidad
};

// Registro de interacciones reales: es la memoria del agente y debe
// conservarse para la revancha del nivel 2.
struct HistorialGuardian
{
    int ataquesNormalesRecibidos = 0;
    int ataquesEspecialesRecibidos = 0;
    int esquivasNormales = 0;
    int esquivasEspeciales = 0;
    int golpesAcertados = 0;
};

// Agente inteligente: percepción, razonamiento, acción y aprendizaje.
class Guardian : public Personaje
{
public:
    Guardian(const ConfiguracionGuardian &configuracion, Dificultad dificultad);

    static ConfiguracionGuardian configuracionNivel1(Dificultad dificultad);
    static ConfiguracionGuardian configuracionFinal(Dificultad dificultad);   // nivel 2

    void establecerPuntoInicial(const QPointF &punto);
    void restablecer();   // vuelve al punto inicial con vida completa (conserva el historial)

    // ---- Agente -----------------------------------------------------------
    void percibir(const QPointF &posicionRobin, bool robinVulnerable);
    void razonar();
    void actuar(double dt);
    void actualizar(double dt) override;   // actuar + animación

    // Robin ataca: el guardián decide si esquiva y aprende de la interacción.
    // Devuelve true si el ataque lo alcanzó.
    bool recibirAtaque(TipoAtaque tipo, int danio);

    // true una sola vez por ataque, en el fotograma en que el golpe toca el suelo.
    bool golpeEnEsteMomento();
    int obtenerDanio() const;
    double obtenerRangoAtaque() const;
    void registrarGolpeAcertado();

    EstadoGuardian obtenerEstado() const;
    bool estaDerrotado() const;
    Dificultad obtenerDificultad() const;

    // Rodeo de obstáculos: durante unos segundos avanza en otra dirección.
    void establecerDesvio(const QPointF &direccion, double segundos);
    bool estaDesviandose() const;
    const HistorialGuardian &obtenerHistorial() const;
    QString describirAprendizaje() const;

    // Memoria heredada: el guardián final empieza con lo aprendido en el
    // nivel 1 (Juego la conserva aunque se destruya el guardián anterior).
    void establecerHistorial(const HistorialGuardian &historialPrevio);

    // ---- Modo lateral (nivel 2) -------------------------------------------
    // Se mueve solo en horizontal, sobre el suelo de su arena [xMinimo, xMaximo],
    // con las animaciones laterales del nivel 2. No cae ni sale de la arena.
    void activarModoLateral(double xMinimo, double xMaximo);

    // Prioridad que el aprendizaje elige para el combate final.
    enum class Prioridad
    {
        Esquiva,       // al menos el 60 % de los ataques fueron especiales
        Contraataque   // en caso contrario
    };
    Prioridad obtenerPrioridad() const;

private:
    // Aprendizaje: registra cada ataque recibido y si lo esquivó.
    void aprender(TipoAtaque tipo, bool esquivado);
    double probabilidadEsquivar(TipoAtaque tipo) const;
    bool predominanEspeciales() const;
    bool predominanNormales() const;

    void cargarAnimaciones();
    void cambiarEstado(EstadoGuardian nuevo);
    void moverHacia(const QPointF &direccion, double factorRapidez);
    void seleccionarAnimacion();
    double duracion(const Animacion &animacion) const;

    ConfiguracionGuardian configuracion;
    Dificultad dificultad;
    HistorialGuardian historial;
    Percepcion percepcion;

    EstadoGuardian estado;
    double tiempoEstado;
    double enfriamientoAtaque;
    bool golpeAplicado;
    QPointF direccionEsquiva;

    QPointF direccionDesvio;
    double tiempoDesvio;

    QPointF puntoInicial;
    double tiempoPatrulla;
    QPointF orientacion;   // última dirección de movimiento

    // Animaciones del nivel 1 (hoja "caminar": f01 frente, f02 espaldas,
    // f03 izquierda, f04 derecha; "ataque": mismas filas).
    Animacion caminarAbajo, caminarArriba, caminarIzquierda, caminarDerecha;
    Animacion ataqueAbajo, ataqueArriba, ataqueIzquierda, ataqueDerecha;
    Animacion herido;
    Animacion derrota;

    // Modo lateral (recursos del nivel 2: los dibujos miran a la izquierda)
    bool modoLateral;
    double arenaMinima;
    double arenaMaxima;
    Animacion reposoLateral;   // movimiento f01
    Animacion caminarLateral;  // movimiento f02
    Animacion ataqueLateral;   // ataque f01
    Animacion heridoLateral;   // danio_derrota f01
    Animacion derrotaLateral;  // danio_derrota f02 (en orden inverso)
    void seleccionarAnimacionLateral();
};

#endif // GUARDIAN_H
