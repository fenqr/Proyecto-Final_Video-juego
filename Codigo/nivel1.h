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

// Nivel 1: terrazas sagradas en vista cenital con cámara fija.
// El escenario completo se diseña en Tiled (nivel1_verificado.tmj).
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

    // Condición de victoria: puzzle resuelto, puerta abierta y guardián
    // derrotado. El nivel termina cuando, cumplida, Robin cruza caminando el
    // umbral de la puerta; tras el diálogo y el fundido, haFinalizado() es true.
    bool nivelCompletado() const;
    bool haFinalizado() const override;
    int numeroNivel() const override;

    // Lo que el guardián aprendió en este nivel. Juego lo guarda antes de
    // destruir el nivel para que el guardián final empiece con esa memoria.
    HistorialGuardian obtenerHistorialGuardian() const;

private:
    // Tablilla arqueológica: nombre del objeto en Tiled y su inscripción.
    struct Tablilla
    {
        QString nombreObjeto;
        QString inscripcion;
        QPointF punto;   // base visible
    };

    // Preparación
    void corregirProfundidades();
    void crearTablillas();
    void crearPilares();
    void prepararPuerta();
    void prepararEfectos();
    void prepararFundido();
    void crearGuardian();

    // Interacciones
    void interactuar();
    void atacar();
    void usarHanaHana();
    void activarPilar(Pilar *pilar);
    void hablarRobin(const QString &rutaRetrato, const std::vector<QString> &paginas);
    void comprobarFinNivel();
    std::vector<QString> describirPendientes() const;

    // Actualizaciones por fotograma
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
    Robin *robin;                    // propiedad de Nivel1
    Guardian *guardian;              // propiedad de Nivel1

    // Acertijo
    Puzzle puzzle;
    std::array<Pilar *, 3> pilares;  // propiedad de Nivel1 (memoria dinámica)
    std::vector<Tablilla> tablillas;
    double bloqueoPilares;           // s restantes sin poder activar pilares

    // Puerta del templo
    const ObjetoMapa *puerta;        // datos del mapa (no propietario)
    std::vector<QPixmap> fotogramasPuerta;
    int fotogramaPuerta;
    double tiempoPuerta;
    bool puertaAnimando;
    bool puertaAbierta;

    // Hana Hana no Mi sobre el pilar lejano
    QGraphicsPixmapItem *efectoHana; // pertenece al nivel (vector elementos)
    FotogramasNormalizados animacionHana;
    int fotogramaHana;
    double tiempoHana;
    bool hanaActiva;
    Pilar *pilarObjetivoHana;        // no propietario

    // Hana Hana no Mi como ataque (manos que brotan bajo el guardián)
    QGraphicsPixmapItem *efectoAtaqueHana;
    FotogramasNormalizados animacionAtaqueHana;
    int fotogramaAtaqueHana;
    double tiempoAtaqueHana;
    bool ataqueHanaActivo;
    bool danioHanaAplicado;
    QPointF puntoImpactoHana;   // donde brotan las manos

    // Barra de vida sobre el guardián
    QGraphicsRectItem *fondoBarraGuardian;
    QGraphicsRectItem *barraGuardian;

    // Umbral de la puerta del templo
    bool umbralLiberado;             // ya se quitó la colisión de la puerta
    QRectF zonaUmbral;               // pisarla termina el nivel
    double tiempoAvisoUmbral;

    // Final del nivel
    QGraphicsRectItem *fundido;      // pertenece al nivel (vector elementos)
    double tiempoFundido;

    // Estado del nivel
    bool guardianDerrotado;
    bool entradaAnunciada;   // ya se avisó que la entrada está despejada
    bool finalPendiente;     // diálogo final abierto; al cerrarse empieza el fundido
    bool fundiendo;
    bool finalizado;
};

#endif // NIVEL1_H
