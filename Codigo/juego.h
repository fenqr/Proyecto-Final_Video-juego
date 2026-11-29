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

private slots:
    void actualizar();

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
    EstadoTeclado teclas;
};

#endif // JUEGO_H
