#pragma once

#include <QElapsedTimer>
#include <QObject>
#include <QPointer>
#include <QProcess>

// A source of JPEG frames of one monitor. Abstract so tests can inject a fake.
class Capture : public QObject {
    Q_OBJECT

public:
    using QObject::QObject;
    virtual void start(const QString &monitor) = 0;
    virtual void stop() = 0;
    virtual bool running() const = 0;

    // Takes every whole JPEG off the front of the buffer and returns the newest,
    // or an empty array when none is whole yet.
    static QByteArray takeFrame(QByteArray &buffer);

signals:
    void frame(const QByteArray &jpeg);
    void failed(const QString &detail);
};

// gpu-screen-recorder grabs the monitor on the GPU, and ffmpeg turns its
// stream into JPEGs, which every browser can show without installing anything.
class ScreenCapture : public Capture {
    Q_OBJECT

public:
    using Capture::Capture;
    ~ScreenCapture() override { stop(); }
    void start(const QString &monitor) override;
    void stop() override;
    bool running() const override { return m_encoder != nullptr || m_snapshot != nullptr; }

private:
    void snapshot();
    void retry(QProcess *process);

    int m_misses = 0;

    QPointer<QProcess> m_snapshot;
    QElapsedTimer m_since;
    QPointer<QProcess> m_grabber;
    QPointer<QProcess> m_encoder;
    QByteArray m_buffer;
};
