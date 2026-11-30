#ifndef NIVEL1_H
#define NIVEL1_H

#include "nivel.h"
#include "puzzle.h"
#include "guardian.h"

#include <QPixmap>
#include <QString>
#include <array>
#include <vector>

class Robin;
class Pilar;
class QGraphicsPixmapItem;
class QGraphicsRectItem;

class Nivel1 : public Nivel
{
public:
    Nivel1(QGraphicsScene *escena, Dificultad dificultad);
    ~Nivel1() override;

    void inicializar() override;
    void actualizar(double dt, const EstadoTeclado &teclas) override;
    void procesarAccion(Accion accion) override;

    Robin *obtenerRobin() const;
    Guardian *obtenerGuardian() const;

    bool nivelCompletado() const;
    bool haFinalizado() const override;
    int numeroNivel() const override;

    HistorialGuardian obtenerHistorialGuardian() const;

private:

    struct Tablilla
    {
        QString nombreObjeto;
        QString inscripcion;
        QPointF punto;
    };

    void corregirProfundidades();
    void crearTablillas();
    void crearPilares();
    void prepararPuerta();
    void prepararEfectos();
    void prepararFundido();
    void crearGuardian();

    void interactuar();
    void atacar();
    void usarHanaHana();
    void activarPilar(Pilar *pilar);
    void hablarRobin(const QString &rutaRetrato, const std::vector<QString> &paginas);
    void comprobarFinNivel();
    std::vector<QString> describirPendientes() const;

    void actualizarGuardian(double dt);
    void buscarDesvioGuardian();
    void actualizarBarraGuardian();
    void comprobarDerrotaRobin();
    void iniciarAperturaPuerta();
    void actualizarPuerta(double dt);
    void actualizarEfectoHana(double dt);
    void actualizarAtaqueHana(double dt);
    void comprobarUmbral(double dt);
    void actualizarFinal(double dt);

    Dificultad dificultad;
    Robin *robin;
    Guardian *guardian;

    Puzzle puzzle;
    std::array<Pilar *, 3> pilares;
    std::vector<Tablilla> tablillas;
    double bloqueoPilares;

    const ObjetoMapa *puerta;
    std::vector<QPixmap> fotogramasPuerta;
    int fotogramaPuerta;
    double tiempoPuerta;
    bool puertaAnimando;
    bool puertaAbierta;

    QGraphicsPixmapItem *efectoHana;
    FotogramasNormalizados animacionHana;
    int fotogramaHana;
    double tiempoHana;
    bool hanaActiva;
    Pilar *pilarObjetivoHana;

    QGraphicsPixmapItem *efectoAtaqueHana;
    FotogramasNormalizados animacionAtaqueHana;
    int fotogramaAtaqueHana;
    double tiempoAtaqueHana;
    bool ataqueHanaActivo;
    bool danioHanaAplicado;
    QPointF puntoImpactoHana;

    QGraphicsRectItem *fondoBarraGuardian;
    QGraphicsRectItem *barraGuardian;

    bool umbralLiberado;
    QRectF zonaUmbral;
    double tiempoAvisoUmbral;

    QGraphicsRectItem *fundido;
    double tiempoFundido;

    bool guardianDerrotado;
    bool entradaAnunciada;
    bool finalPendiente;
    bool fundiendo;
    bool finalizado;
};

#endif
