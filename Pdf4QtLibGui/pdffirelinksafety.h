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

#ifndef PDFFIRELINKSAFETY_H
#define PDFFIRELINKSAFETY_H

#include <QMessageBox>
#include <QString>
#include <QUrl>

namespace pdfviewer
{

/// PDF Fire: address of a link of a document. Only web, mail and phone links are opened.
/// A link with another scheme (file, network share, custom protocol) could start a program
/// of the computer, so an invalid address is returned for it. An address without a scheme
/// (www.example.com) is a web address.
inline QUrl getSafeLinkUrl(const QString& text)
{
    const QString trimmed = text.trimmed();
    if (trimmed.isEmpty() || trimmed.startsWith(QLatin1Char('/')) || trimmed.startsWith(QLatin1Char('\\')))
    {
        return QUrl();
    }

    QUrl url(trimmed, QUrl::TolerantMode);
    const QString scheme = url.scheme().toLower();

    if (scheme == QLatin1String("http") || scheme == QLatin1String("https"))
    {
        return url.host().isEmpty() ? QUrl() : url;
    }

    if (scheme == QLatin1String("mailto") || scheme == QLatin1String("tel"))
    {
        return url;
    }

    if (url.isValid() && scheme.isEmpty() && trimmed.startsWith(QLatin1String("www."), Qt::CaseInsensitive))
    {
        return QUrl(QLatin1String("https://") + trimmed, QUrl::TolerantMode);
    }

    return QUrl();
}

/// PDF Fire: asks a question containing a text of the document. The text is displayed as it
/// is - message boxes recognize HTML by default, so a document could disguise the address.
inline bool askPlainTextQuestion(QWidget* parent, const QString& title, const QString& text)
{
    QMessageBox messageBox(QMessageBox::Question, title, text, QMessageBox::Yes | QMessageBox::No, parent);
    messageBox.setTextFormat(Qt::PlainText);
    return messageBox.exec() == QMessageBox::Yes;
}

/// PDF Fire: warning containing a text of the document, see \ref askPlainTextQuestion
inline void showPlainTextWarning(QWidget* parent, const QString& title, const QString& text)
{
    QMessageBox messageBox(QMessageBox::Warning, title, text, QMessageBox::Ok, parent);
    messageBox.setTextFormat(Qt::PlainText);
    messageBox.exec();
}

}   // namespace pdfviewer

#endif // PDFFIRELINKSAFETY_H
