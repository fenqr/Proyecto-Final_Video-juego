#ifndef JUEGO_H
#define JUEGO_H

#include <QMainWindow>
#include <QGraphicsScene>
#include <QGraphicsView>
#include <QElapsedTimer>

#include "nivel.h"
#include "guardian.h"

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

    // Pausa (Escape). Mientras está en pausa el nivel no se actualiza, así que
    // el temporizador del derrumbe tampoco descuenta. La interfaz de menús
    // puede llamar a estas funciones y escuchar la señal pausaCambiada.
    void establecerPausa(bool activa);
    bool estaPausado() const;

protected:
    void keyPressEvent(QKeyEvent *evento) override;
    void keyReleaseEvent(QKeyEvent *evento) override;
    void focusOutEvent(QFocusEvent *evento) override;
    void changeEvent(QEvent *evento) override;

signals:
    // Se emite una vez cuando un nivel termina (después de su fundido a negro).
    // El nivel 2 se conectará aquí para la transición.
    void nivelFinalizado(int numeroNivel);

    // Se emite al entrar o salir de la pausa (para un menú de pausa externo).
    void pausaCambiada(bool activa);

private slots:
    void actualizar();
    void alFinalizarNivel(int numeroNivel);

private:
    // Devuelve true si la tecla es de movimiento y se procesó.
    bool procesarTecla(int tecla, bool presionada);
    void reiniciarTeclas();

    // Sustituye el nivel actual por el nivel 2. Si falla la carga, muestra
    // el error y cierra la ventana (no se lanza la excepción desde un slot).
    void cargarNivel2();

    // La vista muestra la zona que indica el nivel (cámara).
    void sincronizarCamara();

    QGraphicsScene *escena;
    QGraphicsView *vista;
    QTimer *temporizador;
    QElapsedTimer reloj;

    Dificultad dificultad;   // elegida al iniciar; no cambia durante la partida
    Nivel *nivelActual;      // propiedad de Juego
    bool finalNotificado;    // la señal se emite una sola vez por nivel
    bool pausado;
    EstadoTeclado teclas;

    // Memoria del guardián al terminar el nivel 1. Se guarda aquí porque el
    // Nivel1 (y su guardián) se destruyen al pasar al nivel 2.
    HistorialGuardian historialGuardian;
};

#endif // JUEGO_H
