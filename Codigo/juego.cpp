#include "juego.h"
#include "cinematicafinal.h"
#include "gestoraudio.h"
#include "nivel1.h"
#include "nivel2.h"

#include <QColor>
#include <QEvent>
#include <QFocusEvent>
#include <QKeyEvent>
#include <QInputDialog>
#include <QMessageBox>
#include <QStringList>
#include <QPainter>
#include <QResizeEvent>
#include <QTimer>
#include <exception>

namespace
{
constexpr int INTERVALO_MS = 16;
constexpr double DT_MAXIMO = 0.05;
}

Juego::Juego(Dificultad dificultad, QWidget *parent)
    : QMainWindow(parent),
      escena(nullptr),
      vista(nullptr),
      temporizador(nullptr),
      dificultad(dificultad),
      nivelActual(nullptr),
      finalNotificado(false),
      pausado(false),
      cinematica(nullptr),
      cinematicaDePrueba(false)
{
    escena = new QGraphicsScene(this);
    escena->setSceneRect(0, 0, 960, 640);
    escena->setBackgroundBrush(QColor(35, 55, 40));

    vista = new QGraphicsView(escena, this);
    setCentralWidget(vista);

    vista->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    vista->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    vista->setRenderHint(QPainter::SmoothPixmapTransform);

    vista->setFocusPolicy(Qt::NoFocus);
    setFocusPolicy(Qt::StrongFocus);

    actualizarTitulo();
    resize(980, 660);

    GestorAudio *audio = GestorAudio::instancia();

    nivelActual = new Nivel1(escena, dificultad);
    try
    {
        nivelActual->inicializar();
    }
    catch (...)
    {
        delete nivelActual;
        nivelActual = nullptr;
        throw;
    }

    audio->detenerSonidosNivel();
    audio->reproducirMusica(GestorAudio::Musica::Nivel1);
    sincronizarCamara();

    temporizador = new QTimer(this);
    temporizador->setTimerType(Qt::PreciseTimer);
    connect(temporizador, &QTimer::timeout, this, &Juego::actualizar);
    connect(this, &Juego::nivelFinalizado, this, &Juego::alFinalizarNivel);

    reloj.start();
    temporizador->start(INTERVALO_MS);

    setFocus();
}

Juego::~Juego()
{
    if (temporizador != nullptr)
        temporizador->stop();

    delete nivelActual;
    nivelActual = nullptr;
}

void Juego::actualizar()
{
    double dt = reloj.restart() / 1000.0;
    if (dt > DT_MAXIMO)
        dt = DT_MAXIMO;

    if (nivelActual == nullptr || pausado)
        return;

    nivelActual->actualizar(dt, teclas);
    sincronizarCamara();

    if (!finalNotificado && nivelActual->haFinalizado())
    {
        finalNotificado = true;
        emit nivelFinalizado(nivelActual->numeroNivel());
    }
}

void Juego::alFinalizarNivel(int numeroNivel)
{
    if (numeroNivel == 1)
    {
        cargarNivel2();
        return;
    }

    if (numeroNivel == 2)
    {
        setWindowTitle(windowTitle() + " — Aventura completada");
        reproducirCinematicaFinal(false);
    }
}

CinematicaFinal *Juego::obtenerCinematicaFinal() const
{
    return cinematica;
}

void Juego::reproducirCinematicaFinal(bool prueba)
{
    if (cinematica == nullptr)
    {
        cinematica = new CinematicaFinal(this);
        connect(cinematica, &CinematicaFinal::finalizada, this, &Juego::alTerminarCinematica);
    }
    if (cinematica->estaActiva())
        return;

    if (temporizador != nullptr)
        temporizador->stop();
    if (pausado)
    {
        pausado = false;
        if (nivelActual != nullptr)
            nivelActual->mostrarPausa(false);
        GestorAudio::instancia()->pausar(false);
        emit pausaCambiada(false);
    }
    reiniciarTeclas();

    GestorAudio::instancia()->detenerSonidosNivel();
    GestorAudio::instancia()->reproducirMusica(GestorAudio::Musica::Final);

    cinematicaDePrueba = prueba;
    cinematica->setGeometry(centralWidget() != nullptr ? centralWidget()->geometry() : rect());
    cinematica->iniciar();
}

void Juego::alTerminarCinematica()
{
    reiniciarTeclas();
    setFocus();

    if (cinematicaDePrueba)
    {
        cinematicaDePrueba = false;
        if (nivelActual != nullptr && !nivelActual->haFinalizado())
        {
            GestorAudio::instancia()->reproducirMusica(nivelActual->numeroNivel() == 2
                                                           ? GestorAudio::Musica::Nivel2
                                                           : GestorAudio::Musica::Nivel1);
        }
        reloj.restart();
        if (temporizador != nullptr && nivelActual != nullptr)
            temporizador->start();
        return;
    }

    emit aventuraCompletada();
}

void Juego::resizeEvent(QResizeEvent *evento)
{
    QMainWindow::resizeEvent(evento);
    if (cinematica != nullptr && centralWidget() != nullptr)
        cinematica->setGeometry(centralWidget()->geometry());
}

void Juego::actualizarTitulo()
{
    setWindowTitle(QString("Robin - El misterio de Teyuna (%1)")
                       .arg(QString::fromUtf8(etiquetaDificultad(dificultad))));
}

void Juego::elegirDificultadYCargarNivel2()
{
    if (temporizador != nullptr)
        temporizador->stop();

    const QStringList opciones = {QString::fromUtf8(etiquetaDificultad(Dificultad::Facil)),
                                  QString::fromUtf8(etiquetaDificultad(Dificultad::Normal)),
                                  QString::fromUtf8(etiquetaDificultad(Dificultad::Dificil))};
    bool aceptado = false;
    const QString eleccion = QInputDialog::getItem(this, "Nivel 2", "Dificultad:", opciones,
                                                   int(dificultad), false, &aceptado);

    if (aceptado && opciones.contains(eleccion))
    {
        dificultad = static_cast<Dificultad>(opciones.indexOf(eleccion));
        actualizarTitulo();
        cargarNivel2();
    }

    reiniciarTeclas();
    reloj.restart();
    if (temporizador != nullptr && nivelActual != nullptr)
        temporizador->start();
}

void Juego::establecerPausa(bool activa)
{
    if (nivelActual == nullptr || pausado == activa)
        return;

    pausado = activa;
    nivelActual->mostrarPausa(pausado);
    GestorAudio::instancia()->pausar(pausado);
    reiniciarTeclas();
    reloj.restart();
    emit pausaCambiada(pausado);
}

bool Juego::estaPausado() const
{
    return pausado;
}

void Juego::cargarNivel2()
{
    if (const Nivel1 *nivel1 = dynamic_cast<const Nivel1 *>(nivelActual))
        historialGuardian = nivel1->obtenerHistorialGuardian();

    delete nivelActual;
    nivelActual = nullptr;
    pausado = false;

    Nivel *nuevo = new Nivel2(escena, dificultad, historialGuardian);
    try
    {
        nuevo->inicializar();
    }
    catch (const std::exception &error)
    {
        delete nuevo;
        if (temporizador != nullptr)
            temporizador->stop();
        QMessageBox::critical(this, "Error al cargar el nivel 2", QString::fromUtf8(error.what()));
        close();
        return;
    }

    nivelActual = nuevo;
    finalNotificado = false;
    reiniciarTeclas();
    sincronizarCamara();
    reloj.restart();

    GestorAudio::instancia()->detenerSonidosNivel();
    GestorAudio::instancia()->reproducirMusica(GestorAudio::Musica::Nivel2);
}

void Juego::sincronizarCamara()
{
    if (nivelActual == nullptr)
        return;

    const QRectF area = nivelActual->obtenerAreaCamara();
    if (vista->sceneRect() != area)
        vista->setSceneRect(area);
}

void Juego::keyPressEvent(QKeyEvent *evento)
{
    if (evento->isAutoRepeat())
    {
        evento->accept();
        return;
    }

    if (cinematica != nullptr && cinematica->estaActiva())
    {
        evento->accept();
        return;
    }

    if (evento->key() == Qt::Key_Escape)
    {
        establecerPausa(!pausado);
        evento->accept();
        return;
    }

    if (pausado)
    {
        procesarTecla(evento->key(), true);
        evento->accept();
        return;
    }

    if (evento->key() == Qt::Key_F1)
    {
        if (nivelActual != nullptr)
            nivelActual->alternarDepuracion();
        evento->accept();
        return;
    }

    if (evento->key() == Qt::Key_F3)
    {
        evento->accept();
        reproducirCinematicaFinal(true);
        return;
    }

    if (evento->key() == Qt::Key_F2)
    {
        evento->accept();
        elegirDificultadYCargarNivel2();
        return;
    }

    if (evento->key() == Qt::Key_E || evento->key() == Qt::Key_J || evento->key() == Qt::Key_K)
    {
        if (nivelActual != nullptr)
        {
            Accion accion = Accion::Interactuar;
            if (evento->key() == Qt::Key_J)
                accion = Accion::Atacar;
            else if (evento->key() == Qt::Key_K)
                accion = Accion::HanaHana;
            nivelActual->procesarAccion(accion);
        }
        evento->accept();
        return;
    }

    if (procesarTecla(evento->key(), true))
        evento->accept();
    else
        QMainWindow::keyPressEvent(evento);
}

void Juego::keyReleaseEvent(QKeyEvent *evento)
{
    if (evento->isAutoRepeat())
    {
        evento->accept();
        return;
    }

    if (procesarTecla(evento->key(), false))
        evento->accept();
    else
        QMainWindow::keyReleaseEvent(evento);
}

void Juego::focusOutEvent(QFocusEvent *evento)
{
    reiniciarTeclas();
    QMainWindow::focusOutEvent(evento);
}

void Juego::changeEvent(QEvent *evento)
{
    if (evento->type() == QEvent::ActivationChange && !isActiveWindow())
        reiniciarTeclas();

    QMainWindow::changeEvent(evento);
}

bool Juego::procesarTecla(int tecla, bool presionada)
{
    switch (tecla)
    {
    case Qt::Key_W:
        teclas.arriba = presionada;
        return true;
    case Qt::Key_S:
        teclas.abajo = presionada;
        return true;
    case Qt::Key_A:
        teclas.izquierda = presionada;
        return true;
    case Qt::Key_D:
        teclas.derecha = presionada;
        return true;
    case Qt::Key_Space:
        teclas.saltar = presionada;
        return true;
    default:
        return false;
    }
}

void Juego::reiniciarTeclas()
{
    teclas = EstadoTeclado();
}
