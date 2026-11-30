#include "cinematicaintro.h"
#include "gestoraudio.h"
#include "interfazmenu.h"
#include "juego.h"

#include <QApplication>
#include <QMessageBox>
#include <QPointer>
#include <exception>

int main(int argc, char *argv[])
{
    QApplication aplicacion(argc, argv);
    Q_INIT_RESOURCE(recursos);

    try
    {
        InterfazMenu menu;
        CinematicaIntro introduccion;
        QPointer<Juego> juego;
        Dificultad dificultadElegida = Dificultad::Normal;

        QObject::connect(&menu, &InterfazMenu::salir, &aplicacion, &QApplication::quit);

        QObject::connect(&menu, &InterfazMenu::jugar, [&](Dificultad dificultad) {
            dificultadElegida = dificultad;
            introduccion.resize(menu.size());
            introduccion.iniciar();
            menu.hide();
        });

        QObject::connect(&introduccion, &CinematicaIntro::terminada, [&]() {
            try
            {
                juego = new Juego(dificultadElegida);
                juego->setAttribute(Qt::WA_DeleteOnClose);
                QObject::connect(juego, &Juego::aventuraCompletada, &menu, [&]() {
                    if (!juego.isNull())
                    {
                        juego->hide();
                        juego->deleteLater();
                    }
                    menu.mostrarPantalla(InterfazMenu::Pantalla::Creditos);
                });
                juego->resize(introduccion.size());
                juego->show();
                juego->activateWindow();
                juego->setFocus();
            }
            catch (const std::exception &error)
            {
                QMessageBox::critical(nullptr, "Error al iniciar Teyuna", error.what());
                menu.mostrarPantalla(InterfazMenu::Pantalla::Principal);
            }
        });

        menu.mostrarPantalla(InterfazMenu::Pantalla::Principal);
        return aplicacion.exec();
    }
    catch (const std::exception &error)
    {
        QMessageBox::critical(nullptr, "Error al iniciar Teyuna", error.what());
        return 1;
    }
}
