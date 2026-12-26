// MIT License
//
// Copyright (c) 2026 PDF Fire contributors
//
// Permission is hereby granted, free of charge, to any person obtaining a copy
// of this software and associated documentation files (the "Software"), to deal
// in the Software without restriction, including without limitation the rights
// to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
// copies of the Software, and to permit persons to whom the Software is
// furnished to do so, subject to the following conditions:
//
// The above copyright notice and this permission notice shall be included in all
// copies or substantial portions of the Software.
//
// THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
// IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
// FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
// AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
// LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
// OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
// SOFTWARE.

#include "pdffirelinksafety.h"

#include <QtTest>
#include <QPushButton>
#include <QTimer>

class LinkSafetyTest : public QObject
{
    Q_OBJECT

private slots:
    void safeLinks_data();
    void safeLinks();
    void questionShowsPlainText();
};

void LinkSafetyTest::safeLinks_data()
{
    QTest::addColumn<QString>("text");
    QTest::addColumn<QString>("expected");

    QTest::newRow("https") << "https://firehouse360.com/a?b=1&c=2" << "https://firehouse360.com/a?b=1&c=2";
    QTest::newRow("http") << " HTTP://example.com " << "http://example.com";
    QTest::newRow("mailto") << "mailto:chief@example.com" << "mailto:chief@example.com";
    QTest::newRow("tel") << "tel:+17245550100" << "tel:+17245550100";
    QTest::newRow("www") << "www.example.com/x" << "https://www.example.com/x";

    QTest::newRow("file") << "file:///C:/Windows/System32/calc.exe" << "";
    QTest::newRow("file upper case") << "FILE:///usr/bin/true" << "";
    QTest::newRow("drive") << "C:\\Windows\\System32\\calc.exe" << "";
    QTest::newRow("path") << "/usr/bin/true" << "";
    QTest::newRow("network share") << "\\\\server\\share\\x.exe" << "";
    QTest::newRow("network path") << "//server/share/x.exe" << "";
    QTest::newRow("smb") << "smb://server/share" << "";
    QTest::newRow("custom protocol") << "ms-msdt:/id PCWDiagnostic" << "";
    QTest::newRow("javascript") << "javascript:alert(1)" << "";
    QTest::newRow("relative") << "other.pdf" << "";
    QTest::newRow("no host") << "https:///x" << "";
    QTest::newRow("empty") << "" << "";
}

void LinkSafetyTest::safeLinks()
{
    QFETCH(QString, text);
    QFETCH(QString, expected);

    const QUrl url = pdfviewer::getSafeLinkUrl(text);
    QCOMPARE(url.isValid(), !expected.isEmpty());
    QCOMPARE(url.toString(), expected);
}

void LinkSafetyTest::questionShowsPlainText()
{
    Qt::TextFormat format = Qt::AutoText;
    QTimer::singleShot(0, this, [&format]()
    {
        if (QMessageBox* messageBox = qobject_cast<QMessageBox*>(QApplication::activeModalWidget()))
        {
            format = messageBox->textFormat();
            messageBox->button(QMessageBox::No)->click();
        }
    });

    QVERIFY(!pdfviewer::askPlainTextQuestion(nullptr, "Open URL", "Open <b>https://bank.example</b>?"));
    QCOMPARE(format, Qt::PlainText);
}

QTEST_MAIN(LinkSafetyTest)

#include "tst_linksafetytest.moc"
