#include "cinematicaintro.h"
#include "gestoraudio.h"

#include <QColor>
#include <QFontMetricsF>
#include <QKeyEvent>
#include <QMouseEvent>
#include <QPainter>
#include <QTimer>
#include <algorithm>
#include <stdexcept>

namespace
{
constexpr double ANCHO = 960.0;
constexpr double ALTO = 640.0;
constexpr double CARACTERES_POR_SEGUNDO = 45.0;
constexpr double FUNDIDO = 0.4;
constexpr double DURACION_ZOOM = 14.0;
const QString RUTA = ":/recursos/interfaz/cinematica_intro/";
const QRectF BOTON_CONTINUAR(690.0, 14.0, 120.0, 52.0);
const QRectF BOTON_OMITIR(820.0, 14.0, 120.0, 52.0);
const QColor CREMA(246, 234, 206);
}

CinematicaIntro::CinematicaIntro(QWidget *parent)
    : QWidget(parent),
      temporizador(new QTimer(this)),
      indice(0),
      caracteres(0.0),
      tiempoEscena(0.0),
      tiempoSalida(0.0),
      saliendo(false),
      activa(false),
      botonSobre(-1)
{
    setWindowTitle("Robin - El misterio de Teyuna");
    setMouseTracking(true);
    setFocusPolicy(Qt::StrongFocus);
    setAttribute(Qt::WA_OpaquePaintEvent);
    resize(980, 660);

    const char *const nombres[] = {"escena_01_manuscrito", "escena_02_teyuna", "escena_03_expedicion",
                                   "escena_04_entrada"};
    for (const char *nombre : nombres)
        escenas.push_back(cargar(RUTA + "escenas/" + nombre + ".png"));
    cuadroRobin = cargar(RUTA + "dialogos/cuadro_robin.png");
    cuadroNarrador = cargar(RUTA + "dialogos/cuadro_narrador.png");
    continuarNormal = cargar(RUTA + "botones/continuar_normal.png");
    continuarSeleccionado = cargar(RUTA + "botones/continuar_seleccionado.png");
    omitirNormal = cargar(RUTA + "botones/omitir_normal.png");
    omitirSeleccionado = cargar(RUTA + "botones/omitir_seleccionado.png");

    fuente = QFont("Georgia");
    fuente.setStyleHint(QFont::Serif);
    fuente.setPixelSize(16);

    parlamentos = {
        {0, true, "Entre antiguos documentos, Nico Robin descubrió un manuscrito que hablaba de una ciudad "
                  "ancestral escondida entre las montañas de Colombia. Sus misteriosas inscripciones "
                  "despertaron su curiosidad."},
        {0, false, "Una civilización cuyo conocimiento ha sobrevivido al paso del tiempo… Debo investigar."},
        {1, true, "En la Sierra Nevada de Santa Marta se encuentra Teyuna, una antigua ciudad construida por "
                  "los pueblos taironas. Sus terrazas, caminos y estructuras de piedra son testimonio de un "
                  "extraordinario conocimiento ancestral."},
        {1, true, "Durante la década de 1970, nuevas expediciones arqueológicas despertaron el interés por sus "
                  "ruinas, conocidas ancestralmente por los pueblos indígenas de la región."},
        {2, true, "Decidida a comprender el significado del manuscrito, Robin emprendió una expedición hacia "
                  "las profundidades de la selva. Entre caminos olvidados y ruinas cubiertas de vegetación, "
                  "comenzó a descubrir las huellas de una antigua civilización."},
        {2, false, "Cada piedra tiene una historia. Solo debemos aprender a escucharla."},
        {3, true, "Al llegar a las ruinas, Robin encontró tres misteriosos pilares, una entrada sellada y un "
                  "imponente guardián de piedra. Comprendió que descubrir los secretos de aquel lugar no sería "
                  "una tarea sencilla."},
        {3, false, "Tres pilares y una entrada sellada… Estas ruinas esconden algo más que simples piedras. "
                   "Será mejor examinar las inscripciones."},
    };

    temporizador->setTimerType(Qt::PreciseTimer);
    connect(temporizador, &QTimer::timeout, this, &CinematicaIntro::actualizar);
}

QPixmap CinematicaIntro::cargar(const QString &ruta)
{
    QPixmap imagen(ruta);
    if (imagen.isNull())
        throw std::runtime_error("No se pudo cargar el recurso de interfaz: " + ruta.toStdString());
    return imagen;
}

void CinematicaIntro::iniciar()
{
    indice = 0;
    caracteres = 0.0;
    tiempoEscena = 0.0;
    tiempoSalida = 0.0;
    saliendo = false;
    activa = true;
    GestorAudio::instancia()->reproducirMusica(GestorAudio::Musica::Introduccion);
    show();
    raise();
    activateWindow();
    setFocus();
    reloj.start();
    temporizador->start(16);
}

QPointF CinematicaIntro::aLogico(const QPointF &punto) const
{
    const double escala = std::min(width() / ANCHO, height() / ALTO);
    const QPointF origen((width() - ANCHO * escala) / 2.0, (height() - ALTO * escala) / 2.0);
    return (punto - origen) / escala;
}

QRectF CinematicaIntro::cajaDialogo(bool narrador) const
{
    const QPixmap &cuadro = narrador ? cuadroNarrador : cuadroRobin;
    const double ancho = 780.0;
    const double alto = ancho * cuadro.height() / cuadro.width();
    return QRectF((ANCHO - ancho) / 2.0, ALTO - alto - 8.0, ancho, alto);
}

QRectF CinematicaIntro::areaTexto(bool narrador) const
{
    const QRectF caja = cajaDialogo(narrador);
    if (narrador)
        return QRectF(caja.left() + caja.width() * 0.07, caja.top() + caja.height() * 0.32,
                      caja.width() * 0.80, caja.height() * 0.44);
    return QRectF(caja.left() + caja.width() * 0.24, caja.top() + caja.height() * 0.36,
                  caja.width() * 0.64, caja.height() * 0.42);
}

std::vector<QString> CinematicaIntro::partirLineas(const QString &texto, double ancho) const
{
    const QFontMetricsF medidas(fuente);
    std::vector<QString> lineas;
    QString linea;
    for (const QString &palabra : texto.split(' ', Qt::SkipEmptyParts))
    {
        const QString prueba = linea.isEmpty() ? palabra : linea + ' ' + palabra;
        if (!linea.isEmpty() && medidas.horizontalAdvance(prueba) > ancho)
        {
            lineas.push_back(linea);
            linea = palabra;
        }
        else
        {
            linea = prueba;
        }
    }
    if (!linea.isEmpty())
        lineas.push_back(linea);
    return lineas;
}

void CinematicaIntro::continuar()
{
    if (!activa || saliendo)
        return;
    const Parlamento &actual = parlamentos[std::size_t(indice)];
    if (caracteres < actual.texto.size())
    {
        caracteres = actual.texto.size();
        return;
    }
    if (indice + 1 >= int(parlamentos.size()))
    {
        saliendo = true;
        tiempoSalida = 0.0;
        return;
    }
    const bool cambiaEscena = parlamentos[std::size_t(indice + 1)].escena != actual.escena;
    ++indice;
    caracteres = 0.0;
    if (cambiaEscena)
        tiempoEscena = 0.0;
}

void CinematicaIntro::omitir()
{
    if (activa)
        terminar();
}

void CinematicaIntro::terminar()
{
    if (!activa)
        return;
    activa = false;
    temporizador->stop();
    hide();
    emit terminada();
}

void CinematicaIntro::actualizar()
{
    const double dt = std::min(0.05, reloj.restart() / 1000.0);
    tiempoEscena += dt;
    if (tiempoEscena > FUNDIDO)
        caracteres = std::min<double>(parlamentos[std::size_t(indice)].texto.size(),
                                      caracteres + CARACTERES_POR_SEGUNDO * dt);
    if (saliendo)
    {
        tiempoSalida += dt;
        if (tiempoSalida >= FUNDIDO * 2.0)
        {
            terminar();
            return;
        }
    }
    update();
}

void CinematicaIntro::keyPressEvent(QKeyEvent *evento)
{
    evento->accept();
    if (evento->isAutoRepeat())
        return;
    switch (evento->key())
    {
    case Qt::Key_E:
    case Qt::Key_Space:
    case Qt::Key_Return:
    case Qt::Key_Enter:
        continuar();
        break;
    case Qt::Key_Escape:
        omitir();
        break;
    default:
        break;
    }
}

void CinematicaIntro::mouseMoveEvent(QMouseEvent *evento)
{
    const QPointF punto = aLogico(evento->position());
    const int sobre = BOTON_CONTINUAR.contains(punto) ? 0 : BOTON_OMITIR.contains(punto) ? 1 : -1;
    if (sobre != botonSobre)
    {
        botonSobre = sobre;
        update();
    }
}

void CinematicaIntro::mouseReleaseEvent(QMouseEvent *evento)
{
    if (evento->button() != Qt::LeftButton)
        return;
    const QPointF punto = aLogico(evento->position());
    if (BOTON_OMITIR.contains(punto))
        omitir();
    else if (BOTON_CONTINUAR.contains(punto))
        continuar();
}

void CinematicaIntro::dibujarImagenAjustada(QPainter &pintor, const QPixmap &imagen, const QRectF &area) const
{
    QSizeF tamanio = imagen.size();
    tamanio.scale(area.size(), Qt::KeepAspectRatio);
    const QRectF destino(area.center().x() - tamanio.width() / 2.0,
                         area.center().y() - tamanio.height() / 2.0, tamanio.width(), tamanio.height());
    pintor.drawPixmap(destino, imagen, QRectF(imagen.rect()));
}

void CinematicaIntro::paintEvent(QPaintEvent *)
{
    QPainter pintor(this);
    pintor.fillRect(rect(), Qt::black);
    pintor.setRenderHint(QPainter::SmoothPixmapTransform);
    pintor.setRenderHint(QPainter::TextAntialiasing);

    const double escala = std::min(width() / ANCHO, height() / ALTO);
    pintor.translate((width() - ANCHO * escala) / 2.0, (height() - ALTO * escala) / 2.0);
    pintor.scale(escala, escala);
    pintor.setClipRect(QRectF(0.0, 0.0, ANCHO, ALTO));
    pintor.fillRect(QRectF(0.0, 0.0, ANCHO, ALTO), QColor(8, 10, 8));

    if (indice < 0 || indice >= int(parlamentos.size()))
        return;
    const Parlamento &actual = parlamentos[std::size_t(indice)];

    const double progreso = std::min(1.0, tiempoEscena / DURACION_ZOOM);
    const double zoom = 1.0 + 0.05 * progreso * progreso * (3.0 - 2.0 * progreso);
    const QRectF area(ANCHO / 2.0 - ANCHO * zoom / 2.0, ALTO / 2.0 - ALTO * zoom / 2.0,
                      ANCHO * zoom, ALTO * zoom);
    dibujarImagenAjustada(pintor, escenas[std::size_t(actual.escena)], area);

    const QRectF caja = cajaDialogo(actual.narrador);
    pintor.drawPixmap(caja, actual.narrador ? cuadroNarrador : cuadroRobin,
                      QRectF((actual.narrador ? cuadroNarrador : cuadroRobin).rect()));

    const QRectF texto = areaTexto(actual.narrador);
    pintor.setFont(fuente);
    pintor.setPen(CREMA);
    const QFontMetricsF medidas(fuente);
    int restantes = int(caracteres);
    double y = texto.top() + medidas.ascent();
    for (const QString &linea : partirLineas(actual.texto, texto.width()))
    {
        if (restantes <= 0)
            break;
        pintor.drawText(QPointF(texto.left(), y), linea.left(restantes));
        restantes -= int(linea.size()) + 1;
        y += medidas.lineSpacing();
    }

    dibujarImagenAjustada(pintor, botonSobre == 0 ? continuarSeleccionado : continuarNormal, BOTON_CONTINUAR);
    dibujarImagenAjustada(pintor, botonSobre == 1 ? omitirSeleccionado : omitirNormal, BOTON_OMITIR);

    double negro = 1.0 - std::min(1.0, tiempoEscena / FUNDIDO);
    if (saliendo)
        negro = std::max(negro, std::min(1.0, tiempoSalida / (FUNDIDO * 2.0)));
    if (negro > 0.0)
        pintor.fillRect(QRectF(0.0, 0.0, ANCHO, ALTO), QColor(0, 0, 0, int(255 * negro)));
}
