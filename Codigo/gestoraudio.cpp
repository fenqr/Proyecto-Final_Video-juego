#include "gestoraudio.h"

#include <QAudioOutput>
#include <QCoreApplication>
#include <QMediaPlayer>
#include <QRandomGenerator>
#include <QSoundEffect>
#include <QUrl>
#include <algorithm>

GestorAudio *GestorAudio::unico = nullptr;

namespace
{
const QString CARPETA_EFECTOS = "qrc:/recursos/audio/efectos/";
const QString CARPETA_VOCES = "qrc:/recursos/audio/voces/";
}

GestorAudio *GestorAudio::instancia()
{
    if (unico == nullptr)
        unico = new GestorAudio(QCoreApplication::instance());
    return unico;
}

void GestorAudio::efecto(Efecto cual)
{
    instancia()->reproducirEfecto(cual);
}

void GestorAudio::voz(Voz cual)
{
    instancia()->reproducirVoz(cual);
}

GestorAudio::GestorAudio(QObject *parent)
    : QObject(parent),
      reproductor(new QMediaPlayer(this)),
      salidaMusica(new QAudioOutput(this)),
      musicaActual(Musica::Ninguna),
      musicaPausada(false),
      vozActual(nullptr),
      prioridadVozActual(0),
      volumenEfectos(VOLUMEN_EFECTOS),
      volumenVoces(VOLUMEN_VOCES)
{
    connect(this, &QObject::destroyed, []() { unico = nullptr; });

    reproductor->setAudioOutput(salidaMusica);
    salidaMusica->setVolume(float(VOLUMEN_MUSICA));
    reproductor->setLoops(QMediaPlayer::Infinite);

    efectos[Efecto::HanaHana] = crearSonido(CARPETA_EFECTOS + "hana_hana.wav", volumenEfectos);
    efectos[Efecto::AtaqueEspecial] = crearSonido(CARPETA_EFECTOS + "ataque_especial.wav", volumenEfectos);
    efectos[Efecto::Pilar] = crearSonido(CARPETA_EFECTOS + "pilar.wav", volumenEfectos);
    efectos[Efecto::Puerta] = crearSonido(CARPETA_EFECTOS + "puerta.wav", volumenEfectos);
    efectos[Efecto::ErrorAcertijo] = crearSonido(CARPETA_EFECTOS + "error_acertijo.wav", volumenEfectos);

    const std::vector<std::pair<Voz, std::vector<QString>>> archivos = {
        {Voz::Vamos, {"vamos.wav"}},
        {Voz::YaVeo, {"ya_veo.wav"}},
        {Voz::Oh, {"oh.wav"}},
        {Voz::Sorpresa, {"sorpresa.wav"}},
        {Voz::Logro, {"logro.wav"}},
        {Voz::Alivio, {"alivio.wav"}},
        {Voz::Emocion, {"emocion.wav"}},
        {Voz::Risa, {"risa.wav"}},
        {Voz::Ataque, {"ataque.wav"}},
        {Voz::Dano, {"dano.wav", "dano_2.wav"}},
        {Voz::Salto, {"salto.wav", "salto_2.wav"}},
        {Voz::Muerte, {"muerte.wav"}},
    };
    for (const auto &entrada : archivos)
        for (const QString &archivo : entrada.second)
            voces[entrada.first].push_back(crearSonido(CARPETA_VOCES + archivo, volumenVoces));
}

QSoundEffect *GestorAudio::crearSonido(const QString &ruta, double volumen)
{
    QSoundEffect *sonido = new QSoundEffect(this);
    sonido->setVolume(float(volumen));

    connect(sonido, &QSoundEffect::statusChanged, this, [this, sonido]() {
        auto pedido = std::find(pendientes.begin(), pendientes.end(), sonido);
        if (pedido == pendientes.end())
            return;
        if (sonido->status() == QSoundEffect::Ready)
        {
            pendientes.erase(pedido);
            sonido->play();
        }
        else if (sonido->status() == QSoundEffect::Error)
        {
            pendientes.erase(pedido);
        }
    });

    sonido->setSource(QUrl(ruta));
    return sonido;
}

void GestorAudio::reproducirSonido(QSoundEffect *sonido)
{
    if (sonido == nullptr)
        return;

    if (sonido->status() == QSoundEffect::Ready)
    {
        sonido->play();
        return;
    }
    if (sonido->status() != QSoundEffect::Error
        && std::find(pendientes.begin(), pendientes.end(), sonido) == pendientes.end())
    {
        pendientes.push_back(sonido);
    }
}

QString GestorAudio::rutaMusica(Musica pista)
{
    switch (pista)
    {
    case Musica::Menu:         return "qrc:/recursos/audio/musica/menu.mp3";
    case Musica::Introduccion: return "qrc:/recursos/audio/musica/introduccion.mp3";
    case Musica::Nivel1:       return "qrc:/recursos/audio/musica/nivel1.mp3";
    case Musica::Nivel2:       return "qrc:/recursos/audio/musica/nivel2.mp3";
    case Musica::Final:        return "qrc:/recursos/audio/musica/final.mp3";
    case Musica::Ninguna:      break;
    }
    return QString();
}

void GestorAudio::reproducirMusica(Musica pista)
{
    if (pista == Musica::Ninguna)
    {
        detenerMusica();
        return;
    }

    if (pista == musicaActual && !musicaPausada
        && reproductor->playbackState() == QMediaPlayer::PlayingState)
        return;

    reproductor->stop();
    musicaActual = pista;
    musicaPausada = false;
    reproductor->setSource(QUrl(rutaMusica(pista)));
    reproductor->setLoops(QMediaPlayer::Infinite);
    reproductor->play();
}

void GestorAudio::detenerMusica()
{
    reproductor->stop();
    musicaActual = Musica::Ninguna;
    musicaPausada = false;
}

GestorAudio::Musica GestorAudio::obtenerMusicaActual() const
{
    return musicaActual;
}

void GestorAudio::reproducirMusicaMenu()
{
    reproducirMusica(Musica::Menu);
}

void GestorAudio::reproducirMusicaIntroduccion()
{
    reproducirMusica(Musica::Introduccion);
}

void GestorAudio::reproducirMusicaFinal()
{
    reproducirMusica(Musica::Final);
}

void GestorAudio::reproducirEfecto(Efecto cual)
{
    auto encontrado = efectos.find(cual);
    if (encontrado != efectos.end())
        reproducirSonido(encontrado->second);
}

int GestorAudio::prioridadVoz(Voz cual)
{
    switch (cual)
    {
    case Voz::Salto:
    case Voz::Ataque:
        return 1;
    case Voz::Dano:
        return 2;
    case Voz::Muerte:
        return 4;
    default:
        return 3;
    }
}

void GestorAudio::reproducirVoz(Voz cual)
{
    auto encontrada = voces.find(cual);
    if (encontrada == voces.end() || encontrada->second.empty())
        return;

    const int prioridad = prioridadVoz(cual);
    if (vozActual != nullptr && vozActual->isPlaying())
    {
        if (prioridad < prioridadVozActual)
            return;
        vozActual->stop();
    }

    const std::vector<QSoundEffect *> &variantes = encontrada->second;
    QSoundEffect *elegida = variantes[std::size_t(
        QRandomGenerator::global()->bounded(int(variantes.size())))];

    vozActual = elegida;
    prioridadVozActual = prioridad;
    reproducirSonido(elegida);
}

void GestorAudio::detenerEfectos()
{
    for (auto &entrada : efectos)
    {
        entrada.second->stop();
        pendientes.erase(std::remove(pendientes.begin(), pendientes.end(), entrada.second),
                         pendientes.end());
    }
}

void GestorAudio::detenerVoces()
{
    for (auto &entrada : voces)
    {
        for (QSoundEffect *variante : entrada.second)
        {
            variante->stop();
            pendientes.erase(std::remove(pendientes.begin(), pendientes.end(), variante),
                             pendientes.end());
        }
    }
    vozActual = nullptr;
    prioridadVozActual = 0;
}

void GestorAudio::detenerSonidosNivel()
{
    detenerEfectos();
    detenerVoces();
}

void GestorAudio::pausar(bool activa)
{
    if (activa)
    {
        detenerSonidosNivel();
        if (reproductor->playbackState() == QMediaPlayer::PlayingState)
        {
            reproductor->pause();
            musicaPausada = true;
        }
    }
    else if (musicaPausada)
    {
        musicaPausada = false;
        reproductor->play();
    }
}

void GestorAudio::establecerVolumenMusica(double volumen)
{
    salidaMusica->setVolume(float(qBound(0.0, volumen, 1.0)));
}

void GestorAudio::establecerVolumenEfectos(double volumen)
{
    volumenEfectos = qBound(0.0, volumen, 1.0);
    for (auto &entrada : efectos)
        entrada.second->setVolume(float(volumenEfectos));
}

void GestorAudio::establecerVolumenVoces(double volumen)
{
    volumenVoces = qBound(0.0, volumen, 1.0);
    for (auto &entrada : voces)
        for (QSoundEffect *variante : entrada.second)
            variante->setVolume(float(volumenVoces));
}
