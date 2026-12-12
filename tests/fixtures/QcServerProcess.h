// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <QProcess>
#include <QRegularExpression>
#include <QString>
#include <QStringList>
#include <QTest>

// A dedicated server in its own process for the bot tests (decision E-270): `qtcraft-headless
// --server --console` on 127.0.0.1 and a free port, without mods, in a flat world. Its standard
// output and error are kept together for failure reports; console() writes a line and waits for the
// reply (decision E-1636).
class QcServerProcess
{
public:
    static constexpr int defaultTimeoutMs = 60'000;

    QcServerProcess() = default;
    ~QcServerProcess() { kill(); }

    QcServerProcess(const QcServerProcess &) = delete;
    QcServerProcess &operator=(const QcServerProcess &) = delete;

    // Starts `program` with its data in `dataDirectory` and `extra` after the fixed arguments
    // (seed, view distance, time limit), and waits until it listens. Returns whether it listens; a
    // server that ended or did not name its port in time gives false, output() tells why.
    bool start(const QString &program, const QString &dataDirectory, const QStringList &extra)
    {
        m_output.clear();
        m_port = 0;
        m_process.setProgram(program);
        m_process.setArguments(QStringList{QStringLiteral("--server"), QStringLiteral("--console"), QStringLiteral("--data-dir"), dataDirectory,
                                           QStringLiteral("--bind"), QStringLiteral("127.0.0.1"), QStringLiteral("--port"), QStringLiteral("0"),
                                           QStringLiteral("--no-mods"), QStringLiteral("--generator"), QStringLiteral("flat")}
                               + extra);
        m_process.setProcessChannelMode(QProcess::MergedChannels);
        m_process.start();
        if (!m_process.waitForStarted(defaultTimeoutMs)) {
            return false;
        }
        static const QRegularExpression listening(QStringLiteral("Listening on port (\\d+)"));
        // The wait also ends when the server ended; only a named port counts.
        const bool decided = QTest::qWaitFor([this] {
            read();
            m_port = static_cast<quint16>(listening.match(m_output).captured(1).toUInt());
            return m_port != 0 || m_process.state() == QProcess::NotRunning;
        }, defaultTimeoutMs);
        return decided && m_port != 0;
    }

    // The port the server listens on; 0 before it does.
    quint16 port() const { return m_port; }
    bool isRunning() const { return m_process.state() != QProcess::NotRunning; }

    // Everything the server printed so far.
    QString output()
    {
        read();
        return m_output;
    }

    // The end of the output, or a sanitizer report (it starts with "WARNING:") whole.
    QString report()
    {
        read();
        const qsizetype warning = m_output.indexOf(QStringLiteral("WARNING:"));
        return warning >= 0 ? m_output.mid(warning, 30'000) : m_output.right(8000);
    }

    // Writes `line` on the server console and waits until a reply containing `expected` was printed;
    // whether it was. Without the reply, the output since the line goes to the log.
    bool console(const QString &line, const QString &expected, int timeoutMs = defaultTimeoutMs)
    {
        m_process.write(line.toUtf8() + '\n');
        const qsizetype from = m_output.size();
        const bool answered = QTest::qWaitFor([&] {
            read();
            return m_output.indexOf(expected, from) >= 0;
        }, timeoutMs);
        if (!answered) {
            qWarning("%s", qPrintable(m_output.mid(from)));
        }
        return answered;
    }

    // Stops the server with "stop" on its console and waits for the process; its exit code, or -1
    // when it did not end in time or crashed.
    int stop(int timeoutMs = defaultTimeoutMs)
    {
        m_process.write("stop\n");
        const bool ended = m_process.waitForFinished(timeoutMs);
        read();
        return ended && m_process.exitStatus() == QProcess::NormalExit ? m_process.exitCode() : -1;
    }

    void kill()
    {
        if (isRunning()) {
            m_process.kill();
            m_process.waitForFinished(defaultTimeoutMs);
        }
    }

private:
    void read() { m_output += QString::fromUtf8(m_process.readAll()); }

    QProcess m_process;
    QString m_output;
    quint16 m_port = 0;
};
