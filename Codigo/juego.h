#ifndef JUEGO_H
#define JUEGO_H

#include <QMainWindow>
#include <QGraphicsScene>
#include <QGraphicsView>
#include <QElapsedTimer>

#include "nivel.h"
#include "guardian.h"

class CinematicaFinal;
class QResizeEvent;
class QTimer;
class QKeyEvent;
class QFocusEvent;
class QEvent;

class Juego : public QMainWindow
{
    Q_OBJECT

public:
    explicit Juego(Dificultad dificultad, QWidget *parent = nullptr);
    ~Juego();

    void establecerPausa(bool activa);
    bool estaPausado() const;

    void reproducirCinematicaFinal(bool prueba = false);
    CinematicaFinal *obtenerCinematicaFinal() const;

protected:
    void keyPressEvent(QKeyEvent *evento) override;
    void keyReleaseEvent(QKeyEvent *evento) override;
    void focusOutEvent(QFocusEvent *evento) override;
    void changeEvent(QEvent *evento) override;
    void resizeEvent(QResizeEvent *evento) override;

signals:

    void nivelFinalizado(int numeroNivel);

    void pausaCambiada(bool activa);

    void aventuraCompletada();

private slots:
    void actualizar();
    void alFinalizarNivel(int numeroNivel);
    void alTerminarCinematica();

private:

    bool procesarTecla(int tecla, bool presionada);
    void reiniciarTeclas();

    void cargarNivel2();

    void elegirDificultadYCargarNivel2();
    void actualizarTitulo();

    void sincronizarCamara();

    QGraphicsScene *escena;
    QGraphicsView *vista;
    QTimer *temporizador;
    QElapsedTimer reloj;

    Dificultad dificultad;
    Nivel *nivelActual;
    bool finalNotificado;
    bool pausado;
    EstadoTeclado teclas;

    CinematicaFinal *cinematica;
    bool cinematicaDePrueba;

    HistorialGuardian historialGuardian;
};

#endif
