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

    // Condición de finalización: puzzle resuelto, puerta abierta, guardián
    // derrotado y vestigio recogido.
    bool nivelCompletado() const;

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
    void prepararVestigio();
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
    void actualizarBarraGuardian();
    void comprobarDerrotaRobin();
    void iniciarAperturaPuerta();
    void actualizarPuerta(double dt);
    void actualizarEfectoHana(double dt);
    void actualizarAtaqueHana(double dt);
    void actualizarVestigio(double dt);

    Dificultad dificultad;
    Robin *robin;                    // propiedad de Nivel1
    Guardian *guardian;              // propiedad de Nivel1

    // Acertijo
    Puzzle puzzle;
    std::array<Pilar *, 3> pilares;  // propiedad de Nivel1 (memoria dinámica)
    std::vector<Tablilla> tablillas;

    // Puerta del templo
    const ObjetoMapa *puerta;        // datos del mapa (no propietario)
    std::vector<QPixmap> fotogramasPuerta;
    int fotogramaPuerta;
    double tiempoPuerta;
    bool puertaAnimando;
    bool puertaAbierta;

    // Hana Hana no Mi sobre el pilar lejano
    QGraphicsPixmapItem *efectoHana; // pertenece al nivel (vector elementos)
    std::vector<QPixmap> fotogramasHana;
    int fotogramaHana;
    double tiempoHana;
    bool hanaActiva;
    Pilar *pilarObjetivoHana;        // no propietario

    // Hana Hana no Mi como ataque (manos que brotan bajo el guardián)
    QGraphicsPixmapItem *efectoAtaqueHana;
    std::vector<QPixmap> fotogramasAtaqueHana;
    int fotogramaAtaqueHana;
    double tiempoAtaqueHana;
    bool ataqueHanaActivo;
    bool danioHanaAplicado;

    // Barra de vida sobre el guardián
    QGraphicsRectItem *fondoBarraGuardian;
    QGraphicsRectItem *barraGuardian;

    // Vestigio
    QGraphicsPixmapItem *vestigio;
    std::vector<QPixmap> fotogramasVestigio;
    int fotogramaVestigio;
    double tiempoVestigio;
    QPointF puntoVestigio;

    // Estado del nivel
    bool guardianDerrotado;
    bool vestigioRecogido;
    bool nivelAnunciado;
};

#endif // NIVEL1_H
