#include "interfazmenu.h"
#include "gestoraudio.h"

#include <QColor>
#include <QFont>
#include <QKeyEvent>
#include <QMouseEvent>
#include <QPainter>
#include <QPen>
#include <stdexcept>

namespace
{
constexpr double ANCHO = 960.0;
constexpr double ALTO = 640.0;
const QString RUTA = ":/recursos/interfaz/";
const QColor FONDO_OSCURO(12, 20, 14);
const QColor DORADO(214, 178, 96);
const QColor CREMA(246, 234, 206);

const char *const INTEGRANTES[] = {"Integrante 1 (nombre pendiente)", "Integrante 2 (nombre pendiente)"};
}

InterfazMenu::InterfazMenu(QWidget *parent)
    : QWidget(parent),
      pantalla(Pantalla::Principal),
      seleccion(0),
      presionado(-1)
{
    setWindowTitle("Robin - El misterio de Teyuna");
    setMouseTracking(true);
    setFocusPolicy(Qt::StrongFocus);
    setAttribute(Qt::WA_OpaquePaintEvent);
    resize(980, 660);

    fondoMenu = cargar(RUTA + "menu/fondo_menu.png");
    fondoDificultad = cargar(RUTA + "dificultad/fondo_dificultad.png");
    fondoControles = cargar(RUTA + "controles/fondo_controles.png");
    separador = cargar(RUTA + "comunes/decoraciones/separador_dorado.png");
    ornamento = cargar(RUTA + "comunes/decoraciones/ornamento_piedra.png");
    construirBotones();
}

QPixmap InterfazMenu::cargar(const QString &ruta)
{
    QPixmap imagen(ruta);
    if (imagen.isNull())
        throw std::runtime_error("No se pudo cargar el recurso de interfaz: " + ruta.toStdString());
    return imagen;
}

void InterfazMenu::construirBotones()
{
    const char *const nombresMenu[] = {"jugar", "controles", "creditos", "salir"};
    const Accion accionesMenu[] = {Accion::Jugar, Accion::Controles, Accion::Creditos, Accion::Salir};
    for (int i = 0; i < 4; ++i)
    {
        const QString base = RUTA + "menu/" + nombresMenu[i];
        botonesPrincipal.push_back({QRectF(575.0, 285.0 + i * 72.0, 290.0, 66.0),
                                    cargar(base + "_normal.png"), cargar(base + "_seleccionado.png"),
                                    accionesMenu[i]});
    }

    const char *const nombresDificultad[] = {"facil", "normal", "dificil"};
    const Accion accionesDificultad[] = {Accion::Facil, Accion::Normal, Accion::Dificil};
    for (int i = 0; i < 3; ++i)
    {
        const QString base = RUTA + "dificultad/" + nombresDificultad[i];
        botonesDificultad.push_back({QRectF(300.0, 165.0 + i * 118.0, 460.0, 108.0),
                                     cargar(base + "_normal.png"), cargar(base + "_seleccionado.png"),
                                     accionesDificultad[i]});
    }
    botonesDificultad.push_back({QRectF(770.0, 565.0, 170.0, 62.0),
                                 cargar(RUTA + "comunes/regresar_normal.png"),
                                 cargar(RUTA + "comunes/regresar_seleccionado.png"), Accion::Regresar});

    botonesRegresar.push_back({QRectF(770.0, 572.0, 170.0, 62.0),
                               cargar(RUTA + "comunes/regresar_normal.png"),
                               cargar(RUTA + "comunes/regresar_seleccionado.png"), Accion::Regresar});
}

void InterfazMenu::mostrarPantalla(Pantalla nueva)
{
    pantalla = nueva;
    seleccion = 0;
    presionado = -1;
    if (pantalla == Pantalla::Principal)
        GestorAudio::instancia()->reproducirMusica(GestorAudio::Musica::Menu);
    show();
    raise();
    activateWindow();
    setFocus();
    update();
}

std::vector<InterfazMenu::Boton> &InterfazMenu::botonesActuales()
{
    if (pantalla == Pantalla::Principal)
        return botonesPrincipal;
    if (pantalla == Pantalla::Dificultad)
        return botonesDificultad;
    return botonesRegresar;
}

QPointF InterfazMenu::aLogico(const QPointF &punto) const
{
    const double escala = std::min(width() / ANCHO, height() / ALTO);
    const QPointF origen((width() - ANCHO * escala) / 2.0, (height() - ALTO * escala) / 2.0);
    return (punto - origen) / escala;
}

int InterfazMenu::botonEn(const QPointF &punto)
{
    const std::vector<Boton> &botones = botonesActuales();
    for (int i = 0; i < int(botones.size()); ++i)
        if (botones[std::size_t(i)].caja.contains(punto))
            return i;
    return -1;
}

void InterfazMenu::ejecutar(Accion accion)
{
    switch (accion)
    {
    case Accion::Jugar:     mostrarPantalla(Pantalla::Dificultad); break;
    case Accion::Controles: mostrarPantalla(Pantalla::Controles); break;
    case Accion::Creditos:  mostrarPantalla(Pantalla::Creditos); break;
    case Accion::Salir:     emit salir(); break;
    case Accion::Facil:     emit jugar(Dificultad::Facil); break;
    case Accion::Normal:    emit jugar(Dificultad::Normal); break;
    case Accion::Dificil:   emit jugar(Dificultad::Dificil); break;
    case Accion::Regresar:  mostrarPantalla(Pantalla::Principal); break;
    }
}

void InterfazMenu::keyPressEvent(QKeyEvent *evento)
{
    evento->accept();
    if (evento->isAutoRepeat())
        return;

    std::vector<Boton> &botones = botonesActuales();
    const int cantidad = int(botones.size());
    switch (evento->key())
    {
    case Qt::Key_W:
        seleccion = (seleccion + cantidad - 1) % cantidad;
        break;
    case Qt::Key_S:
        seleccion = (seleccion + 1) % cantidad;
        break;
    case Qt::Key_Return:
    case Qt::Key_Enter:
    case Qt::Key_Space:
        ejecutar(botones[std::size_t(seleccion)].accion);
        return;
    case Qt::Key_Escape:
        if (pantalla != Pantalla::Principal)
            mostrarPantalla(Pantalla::Principal);
        return;
    default:
        return;
    }
    update();
}

void InterfazMenu::mouseMoveEvent(QMouseEvent *evento)
{
    const int indice = botonEn(aLogico(evento->position()));
    if (indice >= 0 && indice != seleccion)
    {
        seleccion = indice;
        update();
    }
}

void InterfazMenu::mousePressEvent(QMouseEvent *evento)
{
    if (evento->button() != Qt::LeftButton)
        return;
    presionado = botonEn(aLogico(evento->position()));
    if (presionado >= 0)
        seleccion = presionado;
    update();
}

void InterfazMenu::mouseReleaseEvent(QMouseEvent *evento)
{
    if (evento->button() != Qt::LeftButton)
        return;
    const int soltado = botonEn(aLogico(evento->position()));
    const int anterior = presionado;
    presionado = -1;
    update();
    if (soltado >= 0 && soltado == anterior)
        ejecutar(botonesActuales()[std::size_t(soltado)].accion);
}

void InterfazMenu::dibujarImagenAjustada(QPainter &pintor, const QPixmap &imagen, const QRectF &area) const
{
    QSizeF tamanio = imagen.size();
    tamanio.scale(area.size(), Qt::KeepAspectRatio);
    const QRectF destino(area.center().x() - tamanio.width() / 2.0,
                         area.center().y() - tamanio.height() / 2.0, tamanio.width(), tamanio.height());
    pintor.drawPixmap(destino, imagen, QRectF(imagen.rect()));
}

void InterfazMenu::dibujarBoton(QPainter &pintor, const Boton &boton, bool seleccionado, bool pulsado) const
{
    QRectF caja = boton.caja;
    if (pulsado)
    {
        const QPointF centro = caja.center();
        caja.setSize(caja.size() * 0.96);
        caja.moveCenter(centro);
    }
    dibujarImagenAjustada(pintor, seleccionado ? boton.seleccionado : boton.normal, caja);
}

void InterfazMenu::dibujarCreditos(QPainter &pintor) const
{
    dibujarImagenAjustada(pintor, ornamento, QRectF(430.0, 30.0, 100.0, 74.0));

    QFont titulo("Georgia");
    titulo.setPixelSize(34);
    titulo.setBold(true);
    pintor.setFont(titulo);
    pintor.setPen(DORADO);
    pintor.drawText(QRectF(0.0, 110.0, ANCHO, 50.0), Qt::AlignCenter, "ROBIN: El misterio de Teyuna");

    dibujarImagenAjustada(pintor, separador, QRectF(330.0, 160.0, 300.0, 40.0));

    QFont texto("Georgia");
    texto.setPixelSize(19);
    pintor.setFont(texto);
    pintor.setPen(CREMA);
    const QStringList lineas = {"Proyecto académico · Informática II",
                                "Universidad de Antioquia · 2026-2",
                                "",
                                QString::fromUtf8(INTEGRANTES[0]),
                                QString::fromUtf8(INTEGRANTES[1]),
                                "",
                                "Nico Robin pertenece a One Piece, de Eiichiro Oda.",
                                "Proyecto académico no oficial: aventura ficticia",
                                "inspirada en Teyuna, Sierra Nevada de Santa Marta."};
    double y = 215.0;
    for (const QString &linea : lineas)
    {
        pintor.drawText(QRectF(0.0, y, ANCHO, 30.0), Qt::AlignCenter, linea);
        y += 34.0;
    }
}

void InterfazMenu::paintEvent(QPaintEvent *)
{
    QPainter pintor(this);
    pintor.fillRect(rect(), Qt::black);
    pintor.setRenderHint(QPainter::SmoothPixmapTransform);
    pintor.setRenderHint(QPainter::Antialiasing);
    pintor.setRenderHint(QPainter::TextAntialiasing);

    const double escala = std::min(width() / ANCHO, height() / ALTO);
    pintor.translate((width() - ANCHO * escala) / 2.0, (height() - ALTO * escala) / 2.0);
    pintor.scale(escala, escala);
    pintor.setClipRect(QRectF(0.0, 0.0, ANCHO, ALTO));
    pintor.fillRect(QRectF(0.0, 0.0, ANCHO, ALTO), FONDO_OSCURO);

    switch (pantalla)
    {
    case Pantalla::Principal:
        dibujarImagenAjustada(pintor, fondoMenu, QRectF(0.0, 0.0, ANCHO, ALTO));
        break;
    case Pantalla::Dificultad:
        dibujarImagenAjustada(pintor, fondoDificultad, QRectF(0.0, 0.0, ANCHO, ALTO));
        break;
    case Pantalla::Controles:
        dibujarImagenAjustada(pintor, fondoControles, QRectF(40.0, 6.0, 880.0, 560.0));
        break;
    case Pantalla::Creditos:
        dibujarCreditos(pintor);
        break;
    }

    const std::vector<Boton> &botones = const_cast<InterfazMenu *>(this)->botonesActuales();
    for (int i = 0; i < int(botones.size()); ++i)
        dibujarBoton(pintor, botones[std::size_t(i)], i == seleccion, i == presionado);
}
