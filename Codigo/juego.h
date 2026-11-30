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

protected:
    void keyPressEvent(QKeyEvent *evento) override;
    void keyReleaseEvent(QKeyEvent *evento) override;
    void focusOutEvent(QFocusEvent *evento) override;
    void changeEvent(QEvent *evento) override;

signals:
    // Se emite una vez cuando un nivel termina (después de su fundido a negro).
    // El nivel 2 se conectará aquí para la transición.
    void nivelFinalizado(int numeroNivel);

private slots:
    void actualizar();
    void alFinalizarNivel(int numeroNivel);

private:
    // Devuelve true si la tecla es de movimiento y se procesó.
    bool procesarTecla(int tecla, bool presionada);
    void reiniciarTeclas();

    QGraphicsScene *escena;
    QGraphicsView *vista;
    QTimer *temporizador;
    QElapsedTimer reloj;

    Dificultad dificultad;   // elegida al iniciar; no cambia durante la partida
    Nivel *nivelActual;      // propiedad de Juego
    bool finalNotificado;    // la señal se emite una sola vez por nivel
    EstadoTeclado teclas;
};

#endif // JUEGO_H
