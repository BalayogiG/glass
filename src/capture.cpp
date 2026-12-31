#include "capture.h"

#include <QTimer>

#include "virtualmonitor.h"

QByteArray Capture::takeFrame(QByteArray &buffer) {
    static const QByteArray start("\xff\xd8", 2), end("\xff\xd9", 2);
    QByteArray newest;
    for (;;) {
        const qsizetype from = buffer.indexOf(start);
        if (from < 0) {
            // The last byte may be the first half of the next start marker.
            buffer = buffer.right(1);
            break;
        }
        const qsizetype to = buffer.indexOf(end, from + 2);
        if (to < 0) {
            buffer.remove(0, from);
            break;
        }
        newest = buffer.mid(from, to + 2 - from);
        buffer.remove(0, to + 2);
    }
    return newest;
}

void ScreenCapture::start(const QString &monitor) {
    stop();
    m_buffer.clear();
    m_misses = 0;
    // gpu-screen-recorder reads real displays only; grim can see a virtual one.
    if (monitor == VirtualMonitor::name())
        return snapshot();
    m_grabber = new QProcess(this);
    m_encoder = new QProcess(this);
    m_grabber->setStandardOutputProcess(m_encoder);
    // Its progress chatter would otherwise fill a pipe nobody reads.
    m_grabber->setStandardErrorFile(QProcess::nullDevice());
    m_encoder->setStandardErrorFile(QProcess::nullDevice());

    connect(m_encoder, &QProcess::readyReadStandardOutput, this, [this] {
        m_buffer += m_encoder->readAllStandardOutput();
        if (const QByteArray jpeg = takeFrame(m_buffer); !jpeg.isEmpty())
            emit frame(jpeg);
        if (m_buffer.size() > 16 * 1024 * 1024)
            m_buffer.clear();
    });
    for (QProcess *process : {m_grabber.data(), m_encoder.data()}) {
        const QString program = process == m_grabber ? "gpu-screen-recorder" : "ffmpeg";
        connect(process, &QProcess::errorOccurred, this, [this, program](QProcess::ProcessError error) {
            if (error == QProcess::FailedToStart) {
                stop();
                emit failed(program);
            }
        });
        connect(process, &QProcess::finished, this, [this, program] {
            stop();
            emit failed(program);
        });
    }

    m_encoder->start("ffmpeg", {"-hide_banner", "-loglevel", "error", "-fflags", "nobuffer", "-flags", "low_delay",
                                "-probesize", "32", "-analyzeduration", "0", "-f", "mpegts", "-i", "pipe:0", "-an",
                                "-vf", "scale='min(1920,iw)':-2", "-c:v", "mjpeg", "-q:v", "10", "-f", "mjpeg",
                                "-flush_packets", "1", "pipe:1"});
    if (m_grabber)
        m_grabber->start("gpu-screen-recorder", {"-w", monitor, "-f", "20", "-k", "h264", "-c", "mpegts", "-q",
                                                 "medium", "-fm", "cfr", "-keyint", "0.5", "-o", "/dev/stdout"});
}

void ScreenCapture::stop() {
    for (QPointer<QProcess> *slot : {&m_grabber, &m_encoder, &m_snapshot}) {
        QProcess *process = *slot;
        *slot = nullptr;
        if (!process)
            continue;
        process->disconnect(this);
        if (process->state() == QProcess::NotRunning) {
            process->deleteLater();
        } else {
            connect(process, &QProcess::finished, process, &QObject::deleteLater);
            process->kill();
        }
    }
}

// One picture after another, each started when the last is done, at no more
// than 30 a second.
void ScreenCapture::snapshot() {
    auto *process = new QProcess(this);
    m_snapshot = process;
    connect(process, &QProcess::errorOccurred, this, [this](QProcess::ProcessError error) {
        if (error == QProcess::FailedToStart) {
            stop();
            emit failed("grim");
        }
    });
    connect(process, &QProcess::finished, this, [this, process](int code, QProcess::ExitStatus status) {
        if (code != 0 || status != QProcess::NormalExit)
            return retry(process);
        m_misses = 0;
        emit frame(process->readAllStandardOutput());
        // A receiver may have stopped or restarted the capture just now.
        if (m_snapshot != process)
            return;
        // It stays the current snapshot until the next one replaces it.
        QTimer::singleShot(qMax<qint64>(0, 33 - m_since.elapsed()), process, [this, process] {
            if (m_snapshot == process) {
                process->deleteLater();
                snapshot();
            }
        });
    });
    m_since.start();
    // -c includes the pointer, which is how you see where you are over there.
    process->start("grim", {"-c", "-o", VirtualMonitor::name(), "-t", "jpeg", "-q", "55", "-"});
}

// grim can miss a frame, for one while the monitor is being moved or resized,
// so it only counts as failed after a few seconds of misses.
void ScreenCapture::retry(QProcess *process) {
    if (++m_misses == 1)
        qWarning("grim missed a frame: %s", process->readAllStandardError().trimmed().constData());
    if (m_misses > 15) {
        qWarning("grim keeps failing, giving up: %s", process->readAllStandardError().trimmed().constData());
        stop();
        emit failed("grim");
        return;
    }
    QTimer::singleShot(200, process, [this, process] {
        if (m_snapshot == process) {
            process->deleteLater();
            snapshot();
        }
    });
}
