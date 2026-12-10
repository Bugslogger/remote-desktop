#include <QGuiApplication>
#include <QQmlApplicationEngine>
int main(int argc, char* argv[]) {
    QGuiApplication app(argc, argv);
    QGuiApplication::setApplicationName("RemoteDesk");
    QGuiApplication::setOrganizationName("RemoteDesk Development");
    QQmlApplicationEngine engine;
    QObject::connect(&engine, &QQmlApplicationEngine::objectCreationFailed,
                     &app, [] { QCoreApplication::exit(1); }, Qt::QueuedConnection);
    engine.loadFromModule("RemoteDesk", "Main");
    return app.exec();
}
