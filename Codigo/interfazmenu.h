#ifndef INTERFAZMENU_H
#define INTERFAZMENU_H

#include "dificultad.h"

#include <QPixmap>
#include <QPointF>
#include <QRectF>
#include <QWidget>
#include <vector>

class QKeyEvent;
class QMouseEvent;
class QPaintEvent;

class InterfazMenu : public QWidget
{
    Q_OBJECT

public:
    enum class Pantalla
    {
        Principal,
        Dificultad,
        Controles,
        Creditos
    };

    explicit InterfazMenu(QWidget *parent = nullptr);

    void mostrarPantalla(Pantalla pantalla);

signals:
    void jugar(Dificultad dificultad);
    void salir();

protected:
    void paintEvent(QPaintEvent *evento) override;
    void keyPressEvent(QKeyEvent *evento) override;
    void mouseMoveEvent(QMouseEvent *evento) override;
    void mousePressEvent(QMouseEvent *evento) override;
    void mouseReleaseEvent(QMouseEvent *evento) override;

private:
    enum class Accion
    {
        Jugar,
        Controles,
        Creditos,
        Salir,
        Facil,
        Normal,
        Dificil,
        Regresar
    };

    struct Boton
    {
        QRectF caja;
        QPixmap normal;
        QPixmap seleccionado;
        Accion accion;
    };

    static QPixmap cargar(const QString &ruta);
    void construirBotones();
    std::vector<Boton> &botonesActuales();
    QPointF aLogico(const QPointF &punto) const;
    int botonEn(const QPointF &punto);
    void ejecutar(Accion accion);
    void dibujarImagenAjustada(QPainter &pintor, const QPixmap &imagen, const QRectF &area) const;
    void dibujarBoton(QPainter &pintor, const Boton &boton, bool seleccionado, bool presionado) const;
    void dibujarCreditos(QPainter &pintor) const;

    Pantalla pantalla;
    int seleccion;
    int presionado;
    QPixmap fondoMenu;
    QPixmap fondoDificultad;
    QPixmap fondoControles;
    QPixmap separador;
    QPixmap ornamento;
    std::vector<Boton> botonesPrincipal;
    std::vector<Boton> botonesDificultad;
    std::vector<Boton> botonesRegresar;
};

#endif
