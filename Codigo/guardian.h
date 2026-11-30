#ifndef GUARDIAN_H
#define GUARDIAN_H

#include "dificultad.h"
#include "personaje.h"

#include <QPointF>
#include <QString>

struct ConfiguracionGuardian
{
    int vida;
    int danio;
    double probabilidadEsquiva;
    double intervaloAtaque;
    double rapidez;
    double rangoDeteccion;
    double rangoAtaque;
};

enum class TipoAtaque
{
    Normal,
    Especial
};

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

struct Percepcion
{
    double distancia = 1e9;
    QPointF direccionARobin;
    bool robinDetectada = false;
    bool robinEnRangoAtaque = false;
    bool robinVulnerable = false;
};

struct HistorialGuardian
{
    int ataquesNormalesRecibidos = 0;
    int ataquesEspecialesRecibidos = 0;
    int esquivasNormales = 0;
    int esquivasEspeciales = 0;
    int golpesAcertados = 0;
};

class Guardian : public Personaje
{
public:
    Guardian(const ConfiguracionGuardian &configuracion, Dificultad dificultad);

    static ConfiguracionGuardian configuracionNivel1(Dificultad dificultad);
    static ConfiguracionGuardian configuracionFinal(Dificultad dificultad);

    void establecerPuntoInicial(const QPointF &punto);
    void restablecer();

    void percibir(const QPointF &posicionRobin, bool robinVulnerable);
    void razonar();
    void actuar(double dt);
    void actualizar(double dt) override;

    bool recibirAtaque(TipoAtaque tipo, int danio);

    bool golpeEnEsteMomento();
    int obtenerDanio() const;
    double obtenerRangoAtaque() const;
    void registrarGolpeAcertado();

    EstadoGuardian obtenerEstado() const;
    bool estaDerrotado() const;
    Dificultad obtenerDificultad() const;

    void establecerDesvio(const QPointF &direccion, double segundos);
    bool estaDesviandose() const;
    const HistorialGuardian &obtenerHistorial() const;
    QString describirAprendizaje() const;

    void establecerHistorial(const HistorialGuardian &historialPrevio);

    void activarModoLateral(double xMinimo, double xMaximo);

    enum class Prioridad
    {
        Esquiva,
        Contraataque
    };
    Prioridad obtenerPrioridad() const;

private:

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
    QPointF orientacion;

    Animacion caminarAbajo, caminarArriba, caminarIzquierda, caminarDerecha;
    Animacion ataqueAbajo, ataqueArriba, ataqueIzquierda, ataqueDerecha;
    Animacion herido;
    Animacion derrota;

    bool modoLateral;
    double arenaMinima;
    double arenaMaxima;
    Animacion reposoLateral;
    Animacion caminarLateral;
    Animacion ataqueLateral;
    Animacion heridoLateral;
    Animacion derrotaLateral;
    void seleccionarAnimacionLateral();
};

#endif
