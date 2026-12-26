// MIT License
//
// Copyright (c) 2018-2026 Jakub Melka and Contributors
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

#include "pdfprogramcontroller.h"
#include "pdffirepermissions.h"
#include "pdffirepageorganizer.h"
#include "pdfdrawwidget.h"
#include "pdfannotation.h"
#include "pdfform.h"
#include "pdfdocumentwriter.h"
#include "pdfadvancedtools.h"
#include "pdffireaddtexttool.h"
#include "pdfdrawspacecontroller.h"
#include "pdfwidgetutils.h"
#include "pdfconstants.h"
#include "pdfdocumentbuilder.h"
#include "pdfcertificatemanagerdialog.h"
#include "pdfwidgetutils.h"

#include "pdfviewersettings.h"
#include "pdfundoredomanager.h"
#include "pdfrendertoimagesdialog.h"
#include "pdfoptimizedocumentdialog.h"
#include "pdfoptimizeimagesdialog.h"
#include "pdfsanitizedocumentdialog.h"
#include "pdfcreatebitonaldocumentdialog.h"
#include "pdfviewersettingsdialog.h"
#include "pdfaboutdialog.h"
#include "pdfrenderingerrorswidget.h"
#include "pdfpagegeometrydialog.h"
#include "pdfsendmail.h"
#include "pdfrecentfilemanager.h"
#include "pdftexttospeech.h"
#include "pdfencryptionsettingsdialog.h"
#include "pdfwidgetannotation.h"
#include "pdfwidgetformmanager.h"
#include "pdfactioncombobox.h"
#include "pdffullscreenwidget.h"
#include "pdfpagegeometry.h"

#include <QMenu>
#include <QPrinter>
#include <QPrintDialog>
#include "pdffireprintdialog.h"
#include "pdffireemaildialog.h"
#include <QBuffer>
#include <QMessageBox>
#include <QDesktopServices>
#include <QApplication>
#include <QFileDialog>
#include <QtConcurrent/QtConcurrent>
#include <QInputDialog>
#include <QMainWindow>
#include <QToolBar>
#include <QXmlStreamWriter>
#include <QMenuBar>
#include <QComboBox>
#include <QStandardPaths>
#include <QEventLoop>
#include <QProgressDialog>
#include <QThread>

#include "pdffirelinksafety.h"

#include "pdfdbgheap.h"

#ifdef Q_OS_WIN
#include <windows.h>
#endif

#include "config.h"

#if defined(PDF4QT_USE_PRAGMA_LIB)
#pragma comment(lib, "Shell32")
#endif

namespace pdfviewer
{

PDFActionManager::PDFActionManager(QObject* parent) :
    BaseClass(parent),
    m_actions(),
    m_actionGroups()
{

}

QToolButton* PDFActionManager::createToolButtonForActionGroup(ActionGroup group, QWidget* parent) const
{
    QActionGroup* actionGroup = getActionGroup(group);

    if (!actionGroup)
    {
        return nullptr;
    }

    QToolButton* toolButton = new QToolButton(parent);
    toolButton->setPopupMode(QToolButton::MenuButtonPopup);
    toolButton->setMenu(new QMenu(toolButton));
    QList<QAction*> actions = actionGroup->actions();
    auto onInsertStickyNotesActionTriggered = [toolButton](QAction* action)
    {
        if (action)
        {
            toolButton->setDefaultAction(action);
        }
    };
    connect(actionGroup, &QActionGroup::triggered, toolButton, onInsertStickyNotesActionTriggered);
    for (QAction* action : actions)
    {
        toolButton->menu()->addAction(action);
    }
    toolButton->setDefaultAction(actions.front());

    return toolButton;
}

void PDFActionManager::setShortcut(Action type, QKeySequence sequence)
{
    if (QAction* action = getAction(type))
    {
        action->setShortcut(sequence);
    }
}

void PDFActionManager::setUserData(Action type, QVariant userData)
{
    if (QAction* action = getAction(type))
    {
        action->setData(userData);
    }
}

void PDFActionManager::setEnabled(Action type, bool enabled)
{
    if (QAction* action = getAction(type))
    {
        action->setEnabled(enabled);
    }
}

void PDFActionManager::setChecked(PDFActionManager::Action type, bool checked)
{
    if (QAction* action = getAction(type))
    {
        action->setChecked(checked);
    }
}

std::vector<QAction*> PDFActionManager::getRenderingOptionActions() const
{
    return getActionList({
         RenderOptionAntialiasing,
         RenderOptionTextAntialiasing,
         RenderOptionSmoothPictures,
         RenderOptionIgnoreOptionalContentSettings,
         RenderOptionDisplayRenderTimes,
         RenderOptionDisplayAnnotations,
         RenderOptionInvertColors,
         RenderOptionGrayscale,
         RenderOptionBitonal,
         RenderOptionHighContrast,
         RenderOptionCustomColors,
         RenderOptionShowTextBlocks,
         RenderOptionShowTextLines});
}

std::vector<QAction*> PDFActionManager::getActions() const
{
    std::vector<QAction*> result;
    result.reserve(LastAction + m_additionalActions.size());

    for (int i = 0; i < LastAction; ++i)
    {
        if (QAction* action = getAction(Action(i)))
        {
            result.push_back(action);
        }
    }

    result.insert(result.cend(), m_additionalActions.cbegin(), m_additionalActions.cend());
    return result;
}

void PDFActionManager::addAdditionalAction(QAction* action)
{
    m_additionalActions.push_back(action);
}

void PDFActionManager::initActions(QSize iconSize, bool initializeStampActions)
{
    setShortcut(Open, QKeySequence::Open);
#ifdef Q_OS_WIN
    setShortcut(Close, QKeyCombination(Qt::CTRL, Qt::Key_W));
    setShortcut(Quit, QKeyCombination(Qt::CTRL, Qt::Key_F4));
#else
    setShortcut(Close, QKeySequence::Close);
    setShortcut(Quit, QKeySequence::Quit);
#endif
    setShortcut(ZoomIn, QKeySequence::ZoomIn);
    setShortcut(ZoomOut, QKeySequence::ZoomOut);
    setShortcut(Find, QKeySequence::Find);
    setShortcut(FindPrevious, QKeySequence::FindPrevious);
    setShortcut(FindNext, QKeySequence::FindNext);
    setShortcut(SelectTextAll, QKeySequence::SelectAll);
    setShortcut(DeselectText, QKeySequence::Deselect);
    setShortcut(CopyText, QKeySequence::Copy);
    setShortcut(RotateRight, QKeySequence("Ctrl+Shift++"));
    setShortcut(RotateLeft, QKeySequence("Ctrl+Shift+-"));
    setShortcut(Print, QKeySequence::Print);
    setShortcut(Undo, QKeySequence::Undo);
    setShortcut(Redo, QKeySequence::Redo);
    setShortcut(Save, QKeySequence::Save);
    setShortcut(SaveAs, QKeySequence::SaveAs);
    setShortcut(GoToDocumentStart, QKeySequence::MoveToStartOfDocument);
    setShortcut(GoToDocumentEnd, QKeySequence::MoveToEndOfDocument);
    setShortcut(GoToNextPage, QKeySequence::MoveToNextPage);
    setShortcut(GoToPreviousPage, QKeySequence::MoveToPreviousPage);
    setShortcut(GoToNextLine, QKeySequence::MoveToNextLine);
    setShortcut(GoToPreviousLine, QKeySequence::MoveToPreviousLine);
    setShortcut(BookmarkPage, QKeySequence("Ctrl+M"));
    setShortcut(BookmarkGoToNext, QKeySequence("Ctrl+."));
    setShortcut(BookmarkGoToPrevious, QKeySequence("Ctrl+,"));
    setShortcut(FullscreenMode, QKeySequence("Ctrl+L"));
    setShortcut(PageGeometry, QKeySequence("Ctrl+Shift+R"));

    if (hasActions({ CreateStickyNoteComment, CreateStickyNoteHelp, CreateStickyNoteInsert, CreateStickyNoteKey, CreateStickyNoteNewParagraph, CreateStickyNoteNote, CreateStickyNoteParagraph }))
    {
        m_actionGroups[CreateStickyNoteGroup] = new QActionGroup(this);
        m_actionGroups[CreateStickyNoteGroup]->setExclusionPolicy(QActionGroup::ExclusionPolicy::ExclusiveOptional);
        m_actionGroups[CreateStickyNoteGroup]->addAction(getAction(CreateStickyNoteComment));
        m_actionGroups[CreateStickyNoteGroup]->addAction(getAction(CreateStickyNoteHelp));
        m_actionGroups[CreateStickyNoteGroup]->addAction(getAction(CreateStickyNoteInsert));
        m_actionGroups[CreateStickyNoteGroup]->addAction(getAction(CreateStickyNoteKey));
        m_actionGroups[CreateStickyNoteGroup]->addAction(getAction(CreateStickyNoteNewParagraph));
        m_actionGroups[CreateStickyNoteGroup]->addAction(getAction(CreateStickyNoteNote));
        m_actionGroups[CreateStickyNoteGroup]->addAction(getAction(CreateStickyNoteParagraph));

        getAction(CreateStickyNoteComment)->setData(int(pdf::TextAnnotationIcon::Comment));
        getAction(CreateStickyNoteHelp)->setData(int(pdf::TextAnnotationIcon::Help));
        getAction(CreateStickyNoteInsert)->setData(int(pdf::TextAnnotationIcon::Insert));
        getAction(CreateStickyNoteKey)->setData(int(pdf::TextAnnotationIcon::Key));
        getAction(CreateStickyNoteNewParagraph)->setData(int(pdf::TextAnnotationIcon::NewParagraph));
        getAction(CreateStickyNoteNote)->setData(int(pdf::TextAnnotationIcon::Note));
        getAction(CreateStickyNoteParagraph)->setData(int(pdf::TextAnnotationIcon::Paragraph));

        getAction(CreateStickyNoteComment)->setIcon(pdf::PDFTextAnnotation::createIcon("Comment", iconSize));
        getAction(CreateStickyNoteHelp)->setIcon(pdf::PDFTextAnnotation::createIcon("Help", iconSize));
        getAction(CreateStickyNoteInsert)->setIcon(pdf::PDFTextAnnotation::createIcon("Insert", iconSize));
        getAction(CreateStickyNoteKey)->setIcon(pdf::PDFTextAnnotation::createIcon("Key", iconSize));
        getAction(CreateStickyNoteNewParagraph)->setIcon(pdf::PDFTextAnnotation::createIcon("NewParagraph", iconSize));
        getAction(CreateStickyNoteNote)->setIcon(pdf::PDFTextAnnotation::createIcon("Note", iconSize));
        getAction(CreateStickyNoteParagraph)->setIcon(pdf::PDFTextAnnotation::createIcon("Paragraph", iconSize));
    }

    if (hasActions({ CreateTextHighlight, CreateTextUnderline, CreateTextStrikeout, CreateTextSquiggly }))
    {
        m_actionGroups[CreateTextHighlightGroup] = new QActionGroup(this);
        m_actionGroups[CreateTextHighlightGroup]->setExclusionPolicy(QActionGroup::ExclusionPolicy::ExclusiveOptional);
        m_actionGroups[CreateTextHighlightGroup]->addAction(getAction(CreateTextHighlight));
        m_actionGroups[CreateTextHighlightGroup]->addAction(getAction(CreateTextUnderline));
        m_actionGroups[CreateTextHighlightGroup]->addAction(getAction(CreateTextStrikeout));
        m_actionGroups[CreateTextHighlightGroup]->addAction(getAction(CreateTextSquiggly));

        getAction(CreateTextHighlight)->setData(int(pdf::AnnotationType::Highlight));
        getAction(CreateTextUnderline)->setData(int(pdf::AnnotationType::Underline));
        getAction(CreateTextStrikeout)->setData(int(pdf::AnnotationType::StrikeOut));
        getAction(CreateTextSquiggly)->setData(int(pdf::AnnotationType::Squiggly));
    }

    if (hasActions({ CreateHyperlinkToThisPDFFit, CreateHyperlinkToThisPDFFitH, CreateHyperlinkToThisPDFFitV, CreateHyperlinkToThisPDFFitR,
                     CreateHyperlinkToThisPDFFitB, CreateHyperlinkToThisPDFFitBH, CreateHyperlinkToThisPDFFitBV, CreateHyperlinkToThisPDFXYZ,
                     CreateHyperlinkToThisPDFXYZInheritZoom }))
    {
        m_actionGroups[CreateInDocumentHyperlinkGroup] = new QActionGroup(this);
        m_actionGroups[CreateInDocumentHyperlinkGroup]->setExclusionPolicy(QActionGroup::ExclusionPolicy::ExclusiveOptional);
        m_actionGroups[CreateInDocumentHyperlinkGroup]->addAction(getAction(CreateHyperlinkToThisPDFFit));
        m_actionGroups[CreateInDocumentHyperlinkGroup]->addAction(getAction(CreateHyperlinkToThisPDFFitH));
        m_actionGroups[CreateInDocumentHyperlinkGroup]->addAction(getAction(CreateHyperlinkToThisPDFFitV));
        m_actionGroups[CreateInDocumentHyperlinkGroup]->addAction(getAction(CreateHyperlinkToThisPDFFitR));
        m_actionGroups[CreateInDocumentHyperlinkGroup]->addAction(getAction(CreateHyperlinkToThisPDFFitB));
        m_actionGroups[CreateInDocumentHyperlinkGroup]->addAction(getAction(CreateHyperlinkToThisPDFFitBH));
        m_actionGroups[CreateInDocumentHyperlinkGroup]->addAction(getAction(CreateHyperlinkToThisPDFFitBV));
        m_actionGroups[CreateInDocumentHyperlinkGroup]->addAction(getAction(CreateHyperlinkToThisPDFXYZ));
        m_actionGroups[CreateInDocumentHyperlinkGroup]->addAction(getAction(CreateHyperlinkToThisPDFXYZInheritZoom));

        getAction(CreateHyperlinkToThisPDFFit)->setData(int(pdf::DestinationType::Fit));
        getAction(CreateHyperlinkToThisPDFFitH)->setData(int(pdf::DestinationType::FitH));
        getAction(CreateHyperlinkToThisPDFFitV)->setData(int(pdf::DestinationType::FitV));
        getAction(CreateHyperlinkToThisPDFFitR)->setData(int(pdf::DestinationType::FitR));
        getAction(CreateHyperlinkToThisPDFFitB)->setData(int(pdf::DestinationType::FitB));
        getAction(CreateHyperlinkToThisPDFFitBH)->setData(int(pdf::DestinationType::FitBH));
        getAction(CreateHyperlinkToThisPDFFitBV)->setData(int(pdf::DestinationType::FitBV));
        getAction(CreateHyperlinkToThisPDFXYZ)->setData(int(pdf::DestinationType::XYZ));
        getAction(CreateHyperlinkToThisPDFXYZInheritZoom)->setData(int(pdf::DestinationType::XYZ));
        getAction(CreateHyperlinkToThisPDFXYZInheritZoom)->setProperty("inheritZoom", true);
    }

    setUserData(RenderOptionAntialiasing, pdf::PDFRenderer::Antialiasing);
    setUserData(RenderOptionTextAntialiasing, pdf::PDFRenderer::TextAntialiasing);
    setUserData(RenderOptionSmoothPictures, pdf::PDFRenderer::SmoothImages);
    setUserData(RenderOptionIgnoreOptionalContentSettings, pdf::PDFRenderer::IgnoreOptionalContent);
    setUserData(RenderOptionDisplayRenderTimes, pdf::PDFRenderer::DisplayTimes);
    setUserData(RenderOptionDisplayAnnotations, pdf::PDFRenderer::DisplayAnnotations);
    setUserData(RenderOptionInvertColors, pdf::PDFRenderer::ColorAdjust_Invert);
    setUserData(RenderOptionGrayscale, pdf::PDFRenderer::ColorAdjust_Grayscale);
    setUserData(RenderOptionBitonal, pdf::PDFRenderer::ColorAdjust_Bitonal);
    setUserData(RenderOptionHighContrast, pdf::PDFRenderer::ColorAdjust_HighContrast);
    setUserData(RenderOptionCustomColors, pdf::PDFRenderer::ColorAdjust_CustomColors);
    setUserData(RenderOptionShowTextBlocks, pdf::PDFRenderer::DebugTextBlocks);
    setUserData(RenderOptionShowTextLines, pdf::PDFRenderer::DebugTextLines);

    if (initializeStampActions)
    {
        m_actionGroups[CreateStampGroup] = new QActionGroup(this);
        m_actionGroups[CreateStampGroup]->setExclusionPolicy(QActionGroup::ExclusionPolicy::ExclusiveOptional);

        auto createCreateStampAction = [this](Action actionType, pdf::Stamp stamp)
        {
            QString text = pdf::PDFStampAnnotation::getText(stamp, true);
            QAction* action = new QAction(text, this);
            action->setObjectName(QString("actionCreateStamp_%1").arg(int(stamp)));
            action->setData(int(stamp));
            action->setCheckable(true);
            m_actions[actionType] = action;
            m_actionGroups[CreateStampGroup]->addAction(action);
        };

        createCreateStampAction(CreateStampApproved, pdf::Stamp::Approved);
        createCreateStampAction(CreateStampAsIs, pdf::Stamp::AsIs);
        createCreateStampAction(CreateStampConfidential, pdf::Stamp::Confidential);
        createCreateStampAction(CreateStampDepartmental, pdf::Stamp::Departmental);
        createCreateStampAction(CreateStampDraft, pdf::Stamp::Draft);
        createCreateStampAction(CreateStampExperimental, pdf::Stamp::Experimental);
        createCreateStampAction(CreateStampExpired, pdf::Stamp::Expired);
        createCreateStampAction(CreateStampFinal, pdf::Stamp::Final);
        createCreateStampAction(CreateStampForComment, pdf::Stamp::ForComment);
        createCreateStampAction(CreateStampForPublicRelease, pdf::Stamp::ForPublicRelease);
        createCreateStampAction(CreateStampNotApproved, pdf::Stamp::NotApproved);
        createCreateStampAction(CreateStampNotForPublicRelease, pdf::Stamp::NotForPublicRelease);
        createCreateStampAction(CreateStampSold, pdf::Stamp::Sold);
        createCreateStampAction(CreateStampTopSecret, pdf::Stamp::TopSecret);
    }

    m_iconSize = iconSize;
}

void PDFActionManager::styleActions()
{
    if (pdf::PDFWidgetUtils::isDarkTheme())
    {
        qreal devicePixelRatio = qGuiApp->devicePixelRatio();

        // Convert icons to dark theme icons
        pdf::PDFWidgetUtils::convertActionsForDarkTheme(m_actions, m_iconSize, devicePixelRatio);
        pdf::PDFWidgetUtils::convertActionsForDarkTheme(m_additionalActions, m_iconSize, devicePixelRatio);
    }
}

bool PDFActionManager::hasActions(const std::initializer_list<Action>& actionTypes) const
{
    for (Action actionType : actionTypes)
    {
        if (!getAction(actionType))
        {
            return false;
        }
    }

    return true;
}

std::vector<QAction*> PDFActionManager::getActionList(const std::initializer_list<PDFActionManager::Action>& actionTypes) const
{
    std::vector<QAction*> result;
    result.reserve(actionTypes.size());

    for (const Action actionType : actionTypes)
    {
        if (QAction* action = getAction(actionType))
        {
            result.push_back(action);
        }
    }

    return result;
}

PDFProgramController::PDFProgramController(QObject* parent) :
    BaseClass(parent),
    m_actionManager(nullptr),
    m_mainWindow(nullptr),
    m_mainWindowInterface(nullptr),
    m_pdfWidget(nullptr),
    m_settings(new PDFViewerSettings(this)),
    m_undoRedoManager(nullptr),
    m_recentFileManager(new PDFRecentFileManager(this)),
    m_optionalContentActivity(nullptr),
    m_textToSpeech(nullptr),
    m_isDocumentSetInProgress(false),
    m_futureWatcher(nullptr),
    m_CMSManager(new pdf::PDFCMSManager(this)),
    m_toolManager(nullptr),
    m_annotationManager(nullptr),
    m_formManager(nullptr),
    m_bookmarkManager(nullptr),
    m_actionComboBox(nullptr),
    m_isBusy(false),
    m_isSignatureLossConfirmed(false),
    m_isFactorySettingsBeingRestored(false),
    m_progress(nullptr),
    m_loadAllPlugins(false),
    m_isFullscreenMode(false),
    m_fullscreenWidget(nullptr)
{
    connect(&m_fileWatcher, &QFileSystemWatcher::fileChanged, this, &PDFProgramController::onFileChanged);
}

PDFProgramController::~PDFProgramController()
{
    delete m_formManager;
    m_formManager = nullptr;

    delete m_annotationManager;
    m_annotationManager = nullptr;

    delete m_bookmarkManager;
    m_bookmarkManager = nullptr;
}

void PDFProgramController::initializeAnnotationManager()
{
    m_annotationManager = new pdf::PDFWidgetAnnotationManager(m_pdfWidget->getDrawWidgetProxy(), this);
    connect(m_annotationManager, &pdf::PDFWidgetAnnotationManager::actionTriggered, this, &PDFProgramController::onActionTriggered);
    connect(m_annotationManager, &pdf::PDFWidgetAnnotationManager::documentModified, this, &PDFProgramController::onDocumentModified);
    m_pdfWidget->setAnnotationManager(m_annotationManager);
}

void PDFProgramController::initializeFormManager()
{
    m_formManager = new pdf::PDFWidgetFormManager(m_pdfWidget->getDrawWidgetProxy(), this);
    m_formManager->setAnnotationManager(m_annotationManager);
    m_formManager->setAppearanceFlags(m_settings->getSettings().m_formAppearanceFlags);
    m_annotationManager->setFormManager(m_formManager);
    m_pdfWidget->setFormManager(m_formManager);
    connect(m_formManager, &pdf::PDFFormManager::actionTriggered, this, &PDFProgramController::onActionTriggered);
    connect(m_formManager, &pdf::PDFFormManager::documentModified, this, &PDFProgramController::onDocumentModified);
}

void PDFProgramController::initializeBookmarkManager()
{
    m_bookmarkManager = new PDFBookmarkManager(this);
    connect(m_bookmarkManager, &PDFBookmarkManager::bookmarkActivated, this, &PDFProgramController::onBookmarkActivated);
    updateBookmarkSettings();
}

void PDFProgramController::initialize(Features features,
                                      QMainWindow* mainWindow,
                                      IMainWindow* mainWindowInterface,
                                      PDFActionManager* actionManager,
                                      pdf::PDFProgress* progress)
{
    Q_ASSERT(!m_actionManager);
    m_actionManager = actionManager;
    m_progress = progress;
    m_mainWindow = mainWindow;
    m_mainWindowInterface = mainWindowInterface;

    if (QAction* action = m_actionManager->getAction(PDFActionManager::GoToDocumentStart))
    {
        connect(action, &QAction::triggered, this, &PDFProgramController::onActionGoToDocumentStartTriggered);
    }
    if (QAction* action = m_actionManager->getAction(PDFActionManager::GoToDocumentEnd))
    {
        connect(action, &QAction::triggered, this, &PDFProgramController::onActionGoToDocumentEndTriggered);
    }
    if (QAction* action = m_actionManager->getAction(PDFActionManager::GoToNextPage))
    {
        connect(action, &QAction::triggered, this, &PDFProgramController::onActionGoToNextPageTriggered);
    }
    if (QAction* action = m_actionManager->getAction(PDFActionManager::GoToPreviousPage))
    {
        connect(action, &QAction::triggered, this, &PDFProgramController::onActionGoToPreviousPageTriggered);
    }
    if (QAction* action = m_actionManager->getAction(PDFActionManager::GoToNextLine))
    {
        connect(action, &QAction::triggered, this, &PDFProgramController::onActionGoToNextLineTriggered);
    }
    if (QAction* action = m_actionManager->getAction(PDFActionManager::GoToPreviousLine))
    {
        connect(action, &QAction::triggered, this, &PDFProgramController::onActionGoToPreviousLineTriggered);
    }
    if (QAction* action = m_actionManager->getAction(PDFActionManager::ZoomIn))
    {
        connect(action, &QAction::triggered, this, &PDFProgramController::onActionZoomIn);
    }
    if (QAction* action = m_actionManager->getAction(PDFActionManager::ZoomOut))
    {
        connect(action, &QAction::triggered, this, &PDFProgramController::onActionZoomOut);
    }
    for (QAction* action : m_actionManager->getRenderingOptionActions())
    {
        connect(action, &QAction::triggered, this, &PDFProgramController::onActionRenderingOptionTriggered);
    }
    if (QAction* action = m_actionManager->getAction(PDFActionManager::Print))
    {
        connect(action, &QAction::triggered, this, &PDFProgramController::performPrint);
    }
    if (QAction* action = m_actionManager->getAction(PDFActionManager::Save))
    {
        connect(action, &QAction::triggered, this, &PDFProgramController::performSave);
    }
    if (QAction* action = m_actionManager->getAction(PDFActionManager::SaveAs))
    {
        connect(action, &QAction::triggered, this, &PDFProgramController::performSaveAs);
    }
    if (QAction* action = m_actionManager->getAction(PDFActionManager::RotateLeft))
    {
        connect(action, &QAction::triggered, this, &PDFProgramController::onActionRotateLeftTriggered);
    }
    if (QAction* action = m_actionManager->getAction(PDFActionManager::RotateRight))
    {
        connect(action, &QAction::triggered, this, &PDFProgramController::onActionRotateRightTriggered);
    }
    if (QAction* action = m_actionManager->getAction(PDFActionManager::Properties))
    {
        connect(action, &QAction::triggered, this, &PDFProgramController::onActionPropertiesTriggered);
    }
    if (QAction* action = m_actionManager->getAction(PDFActionManager::About))
    {
        connect(action, &QAction::triggered, this, &PDFProgramController::onActionAboutTriggered);
    }
    if (QAction* action = m_actionManager->getAction(PDFActionManager::SendByMail))
    {
        connect(action, &QAction::triggered, this, &PDFProgramController::onActionSendByEMailTriggered);
    }
    if (QAction* action = m_actionManager->getAction(PDFActionManager::RenderToImages))
    {
        connect(action, &QAction::triggered, this, &PDFProgramController::onActionRenderToImagesTriggered);
    }
    if (QAction* action = m_actionManager->getAction(PDFActionManager::Optimize))
    {
        connect(action, &QAction::triggered, this, &PDFProgramController::onActionOptimizeTriggered);
    }
    if (QAction* action = m_actionManager->getAction(PDFActionManager::OptimizeImages))
    {
        connect(action, &QAction::triggered, this, &PDFProgramController::onActionOptimizeImagesTriggered);
    }
    if (QAction* action = m_actionManager->getAction(PDFActionManager::Sanitize))
    {
        connect(action, &QAction::triggered, this, &PDFProgramController::onActionSanitizeTriggered);
    }
    if (QAction* action = m_actionManager->getAction(PDFActionManager::RemoveExternalLinks))
    {
        connect(action, &QAction::triggered, this, &PDFProgramController::onActionRemoveExternalLinksTriggered);
    }
    if (QAction* action = m_actionManager->getAction(PDFActionManager::PageGeometry))
    {
        connect(action, &QAction::triggered, this, &PDFProgramController::onActionPageGeometryTriggered);
    }
    if (QAction* action = m_actionManager->getAction(PDFActionManager::CreateBitonalDocument))
    {
        connect(action, &QAction::triggered, this, &PDFProgramController::onActionCreateBitonalDocumentTriggered);
    }
    if (QAction* action = m_actionManager->getAction(PDFActionManager::Encryption))
    {
        connect(action, &QAction::triggered, this, &PDFProgramController::onActionEncryptionTriggered);
    }
    if (QAction* action = m_actionManager->getAction(PDFActionManager::UnlockPermissions))
    {
        connect(action, &QAction::triggered, this, &PDFProgramController::onActionUnlockPermissionsTriggered);
    }
    if (QAction* action = m_actionManager->getAction(PDFActionManager::FitPage))
    {
        connect(action, &QAction::triggered, this, &PDFProgramController::onActionFitPageTriggered);
    }
    if (QAction* action = m_actionManager->getAction(PDFActionManager::FitWidth))
    {
        connect(action, &QAction::triggered, this, &PDFProgramController::onActionFitWidthTriggered);
    }
    if (QAction* action = m_actionManager->getAction(PDFActionManager::FitHeight))
    {
        connect(action, &QAction::triggered, this, &PDFProgramController::onActionFitHeightTriggered);
    }
    if (QAction* action = m_actionManager->getAction(PDFActionManager::ShowRenderingErrors))
    {
        connect(action, &QAction::triggered, this, &PDFProgramController::onActionRenderingErrorsTriggered);
    }
    if (QAction* action = m_actionManager->getAction(PDFActionManager::PageLayoutSinglePage))
    {
        connect(action, &QAction::triggered, this, &PDFProgramController::onActionPageLayoutSinglePageTriggered);
    }
    if (QAction* action = m_actionManager->getAction(PDFActionManager::PageLayoutContinuous))
    {
        connect(action, &QAction::triggered, this, &PDFProgramController::onActionPageLayoutContinuousTriggered);
    }
    if (QAction* action = m_actionManager->getAction(PDFActionManager::PageLayoutTwoPages))
    {
        connect(action, &QAction::triggered, this, &PDFProgramController::onActionPageLayoutTwoPagesTriggered);
    }
    if (QAction* action = m_actionManager->getAction(PDFActionManager::PageLayoutTwoColumns))
    {
        connect(action, &QAction::triggered, this, &PDFProgramController::onActionPageLayoutTwoColumnsTriggered);
    }
    if (QAction* action = m_actionManager->getAction(PDFActionManager::FullscreenMode))
    {
        connect(action, &QAction::triggered, this, &PDFProgramController::onActionFullscreenModeTriggered);
    }
    if (QAction* action = m_actionManager->getAction(PDFActionManager::PageLayoutFirstPageOnRightSide))
    {
        connect(action, &QAction::triggered, this, &PDFProgramController::onActionFirstPageOnRightSideTriggered);
    }
    if (QAction* action = m_actionManager->getAction(PDFActionManager::Find))
    {
        connect(action, &QAction::triggered, this, &PDFProgramController::onActionFindTriggered);
    }
    if (QAction* action = m_actionManager->getAction(PDFActionManager::Options))
    {
        connect(action, &QAction::triggered, this, &PDFProgramController::onActionOptionsTriggered);
    }
    if (QAction* action = m_actionManager->getAction(PDFActionManager::ResetToFactorySettings))
    {
        connect(action, &QAction::triggered, this, &PDFProgramController::resetSettings);
    }
    if (QAction* action = m_actionManager->getAction(PDFActionManager::ClearRecentFileHistory))
    {
        connect(action, &QAction::triggered, this, &PDFProgramController::clearRecentFileHistory);
    }
    if (QAction* action = m_actionManager->getAction(PDFActionManager::CertificateManager))
    {
        connect(action, &QAction::triggered, this, &PDFProgramController::onActionCertificateManagerTriggered);
    }
    if (QAction* action = m_actionManager->getAction(PDFActionManager::Open))
    {
        connect(action, &QAction::triggered, this, &PDFProgramController::onActionOpenTriggered);
    }
    if (QAction* action = m_actionManager->getAction(PDFActionManager::Close))
    {
        connect(action, &QAction::triggered, this, &PDFProgramController::onActionCloseTriggered);
    }
    if (QAction* action = m_actionManager->getAction(PDFActionManager::GetSource))
    {
        connect(action, &QAction::triggered, this, &PDFProgramController::onActionGetSource);
    }
    if (QAction* action = m_actionManager->getAction(PDFActionManager::BecomeSponsor))
    {
        connect(action, &QAction::triggered, this, &PDFProgramController::onActionBecomeSponsor);
    }
    if (QAction* action = m_actionManager->getAction(PDFActionManager::AutomaticDocumentRefresh))
    {
        connect(action, &QAction::triggered, this, &PDFProgramController::onActionAutomaticDocumentRefresh);
    }
    if (QAction* action = m_actionManager->getAction(PDFActionManager::BookmarkPage))
    {
        connect(action, &QAction::triggered, this, &PDFProgramController::onActionBookmarkPage);
    }
    if (QAction* action = m_actionManager->getAction(PDFActionManager::BookmarkGoToNext))
    {
        connect(action, &QAction::triggered, this, &PDFProgramController::onActionBookmarkGoToNext);
    }
    if (QAction* action = m_actionManager->getAction(PDFActionManager::BookmarkGoToPrevious))
    {
        connect(action, &QAction::triggered, this, &PDFProgramController::onActionBookmarkGoToPrevious);
    }
    if (QAction* action = m_actionManager->getAction(PDFActionManager::BookmarkExport))
    {
        connect(action, &QAction::triggered, this, &PDFProgramController::onActionBookmarkExport);
    }
    if (QAction* action = m_actionManager->getAction(PDFActionManager::BookmarkImport))
    {
        connect(action, &QAction::triggered, this, &PDFProgramController::onActionBookmarkImport);
    }
    if (QAction* action = m_actionManager->getAction(PDFActionManager::BookmarkGenerateAutomatically))
    {
        connect(action, &QAction::triggered, this, &PDFProgramController::onActionBookmarkGenerateAutomatically);
    }

    if (m_recentFileManager)
    {
        connect(m_recentFileManager, &PDFRecentFileManager::fileOpenRequest, this, &PDFProgramController::openDocument);

        for (QAction* action : m_recentFileManager->getActions())
        {
            m_actionManager->addAdditionalAction(action);
        }
    }

    readSettings(Settings(GeneralSettings | PluginsSettings | RecentFileSettings | CertificateSettings));

    m_pdfWidget = new pdf::PDFWidget(m_CMSManager, m_settings->getRendererEngine(), m_mainWindow);
    m_pdfWidget->setObjectName("pdfWidget");
    m_pdfWidget->updateCacheLimits(qsizetype(m_settings->getCompiledPageCacheLimit() * 1024LL), m_settings->getThumbnailsCacheLimit(), m_settings->getFontCacheLimit(), m_settings->getInstancedFontCacheLimit());
    m_pdfWidget->getDrawWidgetProxy()->setProgress(m_progress);

    connect(this, &PDFProgramController::queryPasswordRequest, this, &PDFProgramController::onQueryPasswordRequest, Qt::BlockingQueuedConnection);
    connect(m_pdfWidget->getDrawWidgetProxy(), &pdf::PDFDrawWidgetProxy::drawSpaceChanged, this, &PDFProgramController::onDrawSpaceChanged);
    connect(m_pdfWidget, &pdf::PDFWidget::sceneActivityChanged, this, &PDFProgramController::updateUndoRedoActions);
    connect(m_pdfWidget->getDrawWidgetProxy(), &pdf::PDFDrawWidgetProxy::pageLayoutChanged, this, &PDFProgramController::onPageLayoutChanged);
    connect(m_pdfWidget, &pdf::PDFWidget::pageRenderingErrorsChanged, this, &PDFProgramController::onPageRenderingErrorsChanged, Qt::QueuedConnection);
    connect(m_settings, &PDFViewerSettings::settingsChanged, this, &PDFProgramController::onViewerSettingsChanged);
    connect(m_CMSManager, &pdf::PDFCMSManager::colorManagementSystemChanged, this, &PDFProgramController::onColorManagementSystemChanged);

    if (features.testFlag(TextToSpeech))
    {
        m_textToSpeech = new PDFTextToSpeech(this);
        m_textToSpeech->setProxy(m_pdfWidget->getDrawWidgetProxy());
        m_textToSpeech->setSettings(m_settings);
    }

    initializeAnnotationManager();
    initializeBookmarkManager();

    if (features.testFlag(Forms))
    {
        initializeFormManager();
    }

    if (features.testFlag(Tools))
    {
        initializeToolManager();
    }

    if (features.testFlag(UndoRedo))
    {
        // Connect undo/redo manager
        m_undoRedoManager = new PDFUndoRedoManager(this);
        connect(m_undoRedoManager, &PDFUndoRedoManager::undoRedoStateChanged, this, &PDFProgramController::updateUndoRedoActions);
        connect(m_undoRedoManager, &PDFUndoRedoManager::documentChangeRequest, this, &PDFProgramController::onDocumentUndoRedo);
        connect(m_actionManager->getAction(PDFActionManager::Undo), &QAction::triggered, m_undoRedoManager, &PDFUndoRedoManager::doUndo);
        connect(m_actionManager->getAction(PDFActionManager::Redo), &QAction::triggered, m_undoRedoManager, &PDFUndoRedoManager::doRedo);
        updateUndoRedoSettings();
    }

    if (features.testFlag(Plugins))
    {
        loadPlugins();
    }
}

void PDFProgramController::initActionComboBox(PDFActionComboBox* comboBox)
{
    m_actionComboBox = comboBox;

    if (m_actionComboBox)
    {
        bool updatesEnabled = m_actionComboBox->updatesEnabled();
        m_actionComboBox->setUpdatesEnabled(false);

        for (QAction* action : m_actionManager->getActions())
        {
            m_actionComboBox->addQuickFindAction(action);
        }

        m_actionComboBox->setUpdatesEnabled(updatesEnabled);
    }
}

void PDFProgramController::finishInitialization()
{
    readSettings(Settings(WindowSettings | ActionSettings));

    if (m_textToSpeech)
    {
        m_textToSpeech->setSettings(m_settings);
    }

    updatePageLayoutActions();
    m_mainWindowInterface->updateUI(true);
    onViewerSettingsChanged();
    updateActionsAvailability();
}

void PDFProgramController::performPrint()
{
    // Are we allowed to print in high resolution? If yes, then print in high resolution,
    // otherwise print in low resolution. If this action is triggered, then print operation
    // should be allowed (at least print in low resolution).
    const pdf::PDFObjectStorage& storage = m_pdfDocument->getStorage();
    const pdf::PDFSecurityHandler* securityHandler = storage.getSecurityHandler();
    QPrinter::PrinterMode printerMode = QPrinter::HighResolution;
    if (!securityHandler->isAllowed(pdf::PDFSecurityHandler::Permission::PrintHighResolution))
    {
        printerMode = QPrinter::ScreenResolution;
    }

    // PDF Fire: printing with a preview and the options of the page sizing
    {
        QPrinter printer(printerMode);
        std::vector<pdf::PDFInteger> currentPages = m_pdfWidget->getDrawWidget()->getCurrentPages();
        PDFFirePrintDialog printDialog(m_pdfDocument.data(), m_pdfWidget->getDrawWidgetProxy(), &printer, qMove(currentPages), m_mainWindow);
        if (printDialog.exec() == QDialog::Accepted)
        {
            PDFFirePrintDialog::printPages(&printer, m_pdfDocument.data(), m_pdfWidget->getDrawWidgetProxy(), printDialog.getOptions(), m_progress);
        }
        return;
    }

    // Run print dialog
    QPrinter printer(printerMode);
    QPrintDialog printDialog(&printer, m_mainWindow);
    printDialog.setOptions(QPrintDialog::PrintPageRange | QPrintDialog::PrintShowPageSize | QPrintDialog::PrintCollateCopies | QPrintDialog::PrintSelection);
    printDialog.setOption(QPrintDialog::PrintCurrentPage, m_pdfWidget->getDrawWidget()->getCurrentPages().size() == 1);
    printDialog.setMinMax(1, int(m_pdfDocument->getCatalog()->getPageCount()));
    if (printDialog.exec() == QPrintDialog::Accepted)
    {
        std::vector<pdf::PDFInteger> pageIndices;
        switch (printDialog.printRange())
        {
            case QAbstractPrintDialog::AllPages:
            {
                pageIndices.resize(m_pdfDocument->getCatalog()->getPageCount(), 0);
                std::iota(pageIndices.begin(), pageIndices.end(), 0);
                break;
            }

            case QAbstractPrintDialog::Selection:
            case QAbstractPrintDialog::CurrentPage:
            {
                pageIndices = m_pdfWidget->getDrawWidget()->getCurrentPages();
                break;
            }

            case QAbstractPrintDialog::PageRange:
            {
                const pdf::PDFInteger fromPage = printDialog.fromPage();
                const pdf::PDFInteger toPage = printDialog.toPage();
                const pdf::PDFInteger pageCount = toPage - fromPage + 1;
                if (pageCount > 0)
                {
                    pageIndices.resize(pageCount, 0);
                    std::iota(pageIndices.begin(), pageIndices.end(), fromPage - 1);
                }
                break;
            }

            default:
                Q_ASSERT(false);
                break;
        }

        if (pageIndices.empty())
        {
            // Nothing to be printed
            return;
        }

        pdf::ProgressStartupInfo info;
        info.showDialog = true;
        info.text = tr("Printing document");
        m_progress->start(pageIndices.size(), qMove(info));
        printer.setFullPage(true);
        QPainter painter(&printer);

        const pdf::PDFCatalog* catalog = m_pdfDocument->getCatalog();
        pdf::PDFDrawWidgetProxy* proxy = m_pdfWidget->getDrawWidgetProxy();
        pdf::PDFOptionalContentActivity optionalContentActivity(m_pdfDocument.data(), pdf::OCUsage::Print, nullptr);
        pdf::PDFCMSPointer cms = proxy->getCMSManager()->getCurrentCMS();
        pdf::PDFRenderer renderer(m_pdfDocument.get(), proxy->getFontCache(), cms.data(), &optionalContentActivity, proxy->getFeatures(), proxy->getMeshQualitySettings());

        const pdf::PDFInteger lastPage = pageIndices.back();
        for (const pdf::PDFInteger pageIndex : pageIndices)
        {
            const pdf::PDFPage* page = catalog->getPage(pageIndex);
            Q_ASSERT(page);

            QRectF mediaBox = page->getRotatedMediaBox();
            QRectF paperRect = printer.pageLayout().fullRectPixels(printer.resolution());
            QSizeF scaledSize = mediaBox.size().scaled(paperRect.size(), Qt::KeepAspectRatio);
            mediaBox.setSize(scaledSize);
            mediaBox.moveCenter(paperRect.center());

            renderer.render(&painter, mediaBox, pageIndex);
            m_progress->step();

            if (pageIndex != lastPage)
            {
                if (!printer.newPage())
                {
                    break;
                }
            }
        }

        painter.end();
        m_progress->finish();
    }
}

void PDFProgramController::onActionTriggered(const pdf::PDFAction* action)
{
    Q_ASSERT(action);

    for (const pdf::PDFAction* currentAction : action->getActionList())
    {
        switch (currentAction->getType())
        {
            case pdf::ActionType::GoTo:
            {
                const pdf::PDFActionGoTo* typedAction = dynamic_cast<const pdf::PDFActionGoTo*>(currentAction);
                pdf::PDFDestination destination = typedAction->getDestination();
                if (destination.getDestinationType() == pdf::DestinationType::Named)
                {
                    const QByteArray destinationName = destination.getName();
                    if (const pdf::PDFDestination* targetDestination = m_pdfDocument->getCatalog()->getNamedDestination(destination.getName()))
                    {
                        destination = *targetDestination;
                    }
                    else
                    {
                        QMessageBox::critical(m_mainWindow, tr("Go to action"), tr("Failed to go to destination '%1'. Destination wasn't found.").arg(pdf::PDFEncoding::convertTextString(destinationName)));
                        destination = pdf::PDFDestination();
                    }
                }

                if (destination.getDestinationType() != pdf::DestinationType::Invalid)
                {
                    m_pdfWidget->getDrawWidgetProxy()->goToDestination(destination);
                }

                break;
            }

            case pdf::ActionType::Launch:
            {
                if (!m_settings->getSettings().m_allowLaunchApplications)
                {
                    // Launching of applications is disabled -> continue to next action
                    continue;
                }

                const pdf::PDFActionLaunch* typedAction = dynamic_cast<const pdf::PDFActionLaunch*>(currentAction);
#ifdef Q_OS_WIN
                const pdf::PDFActionLaunch::Win& winSpecification = typedAction->getWinSpecification();
                if (!winSpecification.file.isEmpty())
                {
                    QString message = tr("Would you like to launch application '%1' in working directory '%2' with parameters '%3'?").arg(QString::fromLatin1(winSpecification.file), QString::fromLatin1(winSpecification.directory), QString::fromLatin1(winSpecification.parameters));
                    if (askPlainTextQuestion(m_mainWindow, tr("Launch application"), message))
                    {
                        auto getStringOrNULL = [](const QByteArray& array) -> LPCSTR
                        {
                            if (!array.isEmpty())
                            {
                                return array.data();
                            }
                            return NULL;
                        };

                        const HINSTANCE result = ::ShellExecuteA(NULL, getStringOrNULL(winSpecification.operation), getStringOrNULL(winSpecification.file), getStringOrNULL(winSpecification.parameters), getStringOrNULL(winSpecification.directory), SW_SHOWNORMAL);
                        if (result <= HINSTANCE(32))
                        {
                            // Error occured
                            QMessageBox::warning(m_mainWindow, tr("Launch application"), tr("Executing application failed. Error code is %1.").arg(reinterpret_cast<intptr_t>(result)));
                        }
                    }

                    // Continue next action
                    continue;
                }

                const pdf::PDFFileSpecification& fileSpecification = typedAction->getFileSpecification();
                QString plaftormFileName = fileSpecification.getPlatformFileName();
                if (!plaftormFileName.isEmpty())
                {
                    QString message = tr("Would you like to launch application '%1'?").arg(plaftormFileName);
                    if (askPlainTextQuestion(m_mainWindow, tr("Launch application"), message))
                    {
                        const HINSTANCE result = ::ShellExecuteW(NULL, NULL, plaftormFileName.toStdWString().c_str(), NULL, NULL, SW_SHOWNORMAL);
                        if (result <= HINSTANCE(32))
                        {
                            // Error occured
                            QMessageBox::warning(m_mainWindow, tr("Launch application"), tr("Executing application failed. Error code is %1.").arg(reinterpret_cast<intptr_t>(result)));
                        }
                    }

                    // Continue next action
                    continue;
                }
#endif
                break;
            }

            case pdf::ActionType::URI:
            {
                if (!m_settings->getSettings().m_allowLaunchURI)
                {
                    // Launching of URI is disabled -> continue to next action
                    continue;
                }

                const pdf::PDFActionURI* typedAction = dynamic_cast<const pdf::PDFActionURI*>(currentAction);
                QByteArray URI = m_pdfDocument->getCatalog()->getBaseURI() + typedAction->getURI();
                QString urlString = QString::fromUtf8(URI);

                // PDF Fire: only web, mail and phone links are opened, the address is displayed as it is
                const QUrl url = getSafeLinkUrl(urlString);
                if (!url.isValid())
                {
                    showPlainTextWarning(m_mainWindow, tr("Open URL"), tr("The link '%1' was not opened. For your safety, only web, e-mail and phone links are opened from a document.").arg(urlString));
                    break;
                }

                QString message = tr("Would you like to open URL '%1'?").arg(url.toDisplayString());
                if (askPlainTextQuestion(m_mainWindow, tr("Open URL"), message))
                {
                    if (!QDesktopServices::openUrl(url))
                    {
                        // Error occured
                        showPlainTextWarning(m_mainWindow, tr("Open URL"), tr("Opening url '%1' failed.").arg(url.toDisplayString()));
                    }
                }

                break;
            }

            case pdf::ActionType::Named:
            {
                const pdf::PDFActionNamed* typedAction = dynamic_cast<const pdf::PDFActionNamed*>(currentAction);
                switch (typedAction->getNamedActionType())
                {
                    case pdf::PDFActionNamed::NamedActionType::NextPage:
                        m_pdfWidget->getDrawWidgetProxy()->performOperation(pdf::PDFDrawWidgetProxy::NavigateNextPage);
                        break;

                    case pdf::PDFActionNamed::NamedActionType::PrevPage:
                        m_pdfWidget->getDrawWidgetProxy()->performOperation(pdf::PDFDrawWidgetProxy::NavigatePreviousPage);
                        break;

                    case pdf::PDFActionNamed::NamedActionType::FirstPage:
                        m_pdfWidget->getDrawWidgetProxy()->performOperation(pdf::PDFDrawWidgetProxy::NavigateDocumentStart);
                        break;

                    case pdf::PDFActionNamed::NamedActionType::LastPage:
                        m_pdfWidget->getDrawWidgetProxy()->performOperation(pdf::PDFDrawWidgetProxy::NavigateDocumentEnd);
                        break;

                    default:
                        break;
                }

                break;
            }

            case pdf::ActionType::SetOCGState:
            {
                const pdf::PDFActionSetOCGState* typedAction = dynamic_cast<const pdf::PDFActionSetOCGState*>(currentAction);
                const pdf::PDFActionSetOCGState::StateChangeItems& stateChanges = typedAction->getStateChangeItems();
                const bool isRadioButtonsPreserved = typedAction->isRadioButtonsPreserved();

                if (m_optionalContentActivity)
                {
                    for (const pdf::PDFActionSetOCGState::StateChangeItem& stateChange : stateChanges)
                    {
                        pdf::OCState newState = pdf::OCState::Unknown;
                        switch (stateChange.first)
                        {
                            case pdf::PDFActionSetOCGState::SwitchType::ON:
                                newState = pdf::OCState::ON;
                                break;

                            case pdf::PDFActionSetOCGState::SwitchType::OFF:
                                newState = pdf::OCState::OFF;
                                break;

                            case pdf::PDFActionSetOCGState::SwitchType::Toggle:
                            {
                                pdf::OCState oldState = m_optionalContentActivity->getState(stateChange.second);
                                switch (oldState)
                                {
                                    case pdf::OCState::ON:
                                        newState = pdf::OCState::OFF;
                                        break;

                                    case pdf::OCState::OFF:
                                        newState = pdf::OCState::ON;
                                        break;

                                    case pdf::OCState::Unknown:
                                        break;

                                    default:
                                        Q_ASSERT(false);
                                        break;
                                }

                                break;
                            }

                            default:
                                Q_ASSERT(false);
                        }

                        if (newState != pdf::OCState::Unknown)
                        {
                            m_optionalContentActivity->setState(stateChange.second, newState, isRadioButtonsPreserved);
                        }
                    }
                }

                break;
            }

            case pdf::ActionType::ResetForm:
            {
                // PDF Fire: the action being executed is the current one of the action list,
                // not its head. The form manager does not exist, if forms are not enabled.
                const pdf::PDFActionResetForm* resetFormAction = dynamic_cast<const pdf::PDFActionResetForm*>(currentAction);
                if (m_formManager && resetFormAction)
                {
                    m_formManager->performResetAction(resetFormAction);
                }
                break;
            }

            default:
                break;
        }
    }
}

void PDFProgramController::initializeToolManager()
{
    // Initialize tools
    pdf::PDFToolManager::Actions actions;
    actions.findPrevAction = m_actionManager->getAction(PDFActionManager::FindPrevious);
    actions.findNextAction = m_actionManager->getAction(PDFActionManager::FindNext);
    actions.selectTextToolAction = m_actionManager->getAction(PDFActionManager::ToolSelectText);
    actions.selectTableToolAction = m_actionManager->getAction(PDFActionManager::ToolSelectTable);
    actions.selectAllAction = m_actionManager->getAction(PDFActionManager::SelectTextAll);
    actions.deselectAction = m_actionManager->getAction(PDFActionManager::DeselectText);
    actions.copyTextAction = m_actionManager->getAction(PDFActionManager::CopyText);
    actions.magnifierAction = m_actionManager->getAction(PDFActionManager::ToolMagnifier);
    actions.screenshotToolAction = m_actionManager->getAction(PDFActionManager::ToolScreenshot);
    actions.extractImageAction = m_actionManager->getAction(PDFActionManager::ToolExtractImage);
    m_toolManager = new pdf::PDFToolManager(m_pdfWidget->getDrawWidgetProxy(), actions, this, m_mainWindow);
    m_pdfWidget->setToolManager(m_toolManager);
    updateMagnifierToolSettings();
    connect(m_toolManager, &pdf::PDFToolManager::documentModified, this, &PDFProgramController::onDocumentModified);

    // Add special tools
    if (QActionGroup* stickyNoteGroup = m_actionManager->getActionGroup(PDFActionManager::CreateStickyNoteGroup))
    {
        pdf::PDFCreateStickyNoteTool* createStickyNoteTool = new pdf::PDFCreateStickyNoteTool(m_pdfWidget->getDrawWidgetProxy(), m_toolManager, stickyNoteGroup, this);
        m_toolManager->addTool(createStickyNoteTool);
    }
    if (QAction* action = m_actionManager->getAction(PDFActionManager::CreateHyperlink))
    {
        pdf::PDFCreateHyperlinkTool* createHyperlinkTool = new pdf::PDFCreateHyperlinkTool(m_pdfWidget->getDrawWidgetProxy(), m_toolManager, action, this);
        m_toolManager->addTool(createHyperlinkTool);
    }
    if (QActionGroup* inDocumentHyperlinkGroup = m_actionManager->getActionGroup(PDFActionManager::CreateInDocumentHyperlinkGroup))
    {
        pdf::PDFCreateInDocumentHyperlinkTool* createInDocumentHyperlinkTool = new pdf::PDFCreateInDocumentHyperlinkTool(m_pdfWidget->getDrawWidgetProxy(), m_toolManager, inDocumentHyperlinkGroup, this);
        m_toolManager->addTool(createInDocumentHyperlinkTool);
    }
    if (QAction* action = m_actionManager->getAction(PDFActionManager::InsertPageNumbers))
    {
        pdf::PDFCreateInsertPageNumbersTool* createInsertPageNumbersTool = new pdf::PDFCreateInsertPageNumbersTool(m_pdfWidget->getDrawWidgetProxy(), m_toolManager, action, this);
        m_toolManager->addTool(createInsertPageNumbersTool);
    }
    if (QAction* action = m_actionManager->getAction(PDFActionManager::CreateInlineText))
    {
        pdf::PDFCreateFreeTextTool* createFreeTextTool = new pdf::PDFCreateFreeTextTool(m_pdfWidget->getDrawWidgetProxy(), m_toolManager, action, this);
        m_toolManager->addTool(createFreeTextTool);
    }
    if (QAction* action = m_actionManager->getAction(PDFActionManager::AddText))
    {
        // PDF Fire: Add Text - click anywhere on a page and type
        pdf::PDFFireAddTextTool* addTextTool = new pdf::PDFFireAddTextTool(m_pdfWidget->getDrawWidgetProxy(), m_toolManager, action, this);
        m_toolManager->addTool(addTextTool);
    }
    if (QAction* action = m_actionManager->getAction(PDFActionManager::CreateStraightLine))
    {
        pdf::PDFCreateLineTypeTool* createStraightLineTool = new pdf::PDFCreateLineTypeTool(m_pdfWidget->getDrawWidgetProxy(), m_toolManager, pdf::PDFCreateLineTypeTool::Type::Line, action, this);
        m_toolManager->addTool(createStraightLineTool);
    }
    if (QAction* action = m_actionManager->getAction(PDFActionManager::CreatePolyline))
    {
        pdf::PDFCreateLineTypeTool* createPolylineTool = new pdf::PDFCreateLineTypeTool(m_pdfWidget->getDrawWidgetProxy(), m_toolManager, pdf::PDFCreateLineTypeTool::Type::PolyLine, action, this);
        m_toolManager->addTool(createPolylineTool);
    }
    if (QAction* action = m_actionManager->getAction(PDFActionManager::CreateRectangle))
    {
        pdf::PDFCreateLineTypeTool* createRectangleTool = new pdf::PDFCreateLineTypeTool(m_pdfWidget->getDrawWidgetProxy(), m_toolManager, pdf::PDFCreateLineTypeTool::Type::Rectangle, action, this);
        m_toolManager->addTool(createRectangleTool);
    }
    if (QAction* action = m_actionManager->getAction(PDFActionManager::CreatePolygon))
    {
        pdf::PDFCreateLineTypeTool* createPolygonTool = new pdf::PDFCreateLineTypeTool(m_pdfWidget->getDrawWidgetProxy(), m_toolManager, pdf::PDFCreateLineTypeTool::Type::Polygon, action, this);
        m_toolManager->addTool(createPolygonTool);
    }
    if (QAction* action = m_actionManager->getAction(PDFActionManager::CreateArrow))
    {
        // PDF Fire: an arrow pointing something out
        pdf::PDFCreateLineTypeTool* createArrowTool = new pdf::PDFCreateLineTypeTool(m_pdfWidget->getDrawWidgetProxy(), m_toolManager, pdf::PDFCreateLineTypeTool::Type::Arrow, action, this);
        m_toolManager->addTool(createArrowTool);
    }
    if (QAction* action = m_actionManager->getAction(PDFActionManager::CreateEllipse))
    {
        pdf::PDFCreateEllipseTool* createEllipseTool = new pdf::PDFCreateEllipseTool(m_pdfWidget->getDrawWidgetProxy(), m_toolManager, action, this);
        m_toolManager->addTool(createEllipseTool);
    }
    if (QAction* action = m_actionManager->getAction(PDFActionManager::CreateFreehandCurve))
    {
        pdf::PDFCreateFreehandCurveTool* createFreehandCurveTool = new pdf::PDFCreateFreehandCurveTool(m_pdfWidget->getDrawWidgetProxy(), m_toolManager, action, this);
        m_toolManager->addTool(createFreehandCurveTool);
    }
    if (QActionGroup* stampGroup = m_actionManager->getActionGroup(PDFActionManager::CreateStampGroup))
    {
        pdf::PDFCreateStampTool* createStampTool = new pdf::PDFCreateStampTool(m_pdfWidget->getDrawWidgetProxy(), m_toolManager, stampGroup, this);
        m_toolManager->addTool(createStampTool);
    }
    if (QActionGroup* highlightGroup = m_actionManager->getActionGroup(PDFActionManager::CreateTextHighlightGroup))
    {
        pdf::PDFCreateHighlightTextTool* createHighlightTextTool = new pdf::PDFCreateHighlightTextTool(m_pdfWidget->getDrawWidgetProxy(), m_toolManager, highlightGroup, this);
        m_toolManager->addTool(createHighlightTextTool);
    }
    if (QAction* action = m_actionManager->getAction(PDFActionManager::DeleteAnnotation))
    {
        pdf::PDFDeleteAnnotationTool* deleteAnnotationTool = new pdf::PDFDeleteAnnotationTool(m_pdfWidget->getDrawWidgetProxy(), m_toolManager, action, this);
        m_toolManager->addTool(deleteAnnotationTool);
    }
}

void PDFProgramController::onActionGoToDocumentStartTriggered()
{
    m_pdfWidget->getDrawWidgetProxy()->performOperation(pdf::PDFDrawWidgetProxy::NavigateDocumentStart);
}

void PDFProgramController::onActionGoToDocumentEndTriggered()
{
    m_pdfWidget->getDrawWidgetProxy()->performOperation(pdf::PDFDrawWidgetProxy::NavigateDocumentEnd);
}

void PDFProgramController::onActionGoToNextPageTriggered()
{
    m_pdfWidget->getDrawWidgetProxy()->performOperation(pdf::PDFDrawWidgetProxy::NavigateNextPage);
}

void PDFProgramController::onActionGoToPreviousPageTriggered()
{
    m_pdfWidget->getDrawWidgetProxy()->performOperation(pdf::PDFDrawWidgetProxy::NavigatePreviousPage);
}

void PDFProgramController::onActionGoToNextLineTriggered()
{
    m_pdfWidget->getDrawWidgetProxy()->performOperation(pdf::PDFDrawWidgetProxy::NavigateNextStep);
}

void PDFProgramController::onActionGoToPreviousLineTriggered()
{
    m_pdfWidget->getDrawWidgetProxy()->performOperation(pdf::PDFDrawWidgetProxy::NavigatePreviousStep);
}

void PDFProgramController::onActionZoomIn()
{
    m_pdfWidget->getDrawWidgetProxy()->performOperation(pdf::PDFDrawWidgetProxy::ZoomIn);
}

void PDFProgramController::onActionZoomOut()
{
    m_pdfWidget->getDrawWidgetProxy()->performOperation(pdf::PDFDrawWidgetProxy::ZoomOut);
}

void PDFProgramController::onActionRenderingOptionTriggered(bool checked)
{
    QAction* action = qobject_cast<QAction*>(sender());
    Q_ASSERT(action);

    pdf::PDFRenderer::Features features = m_settings->getFeatures();
    pdf::PDFRenderer::Feature affectedFeature = static_cast<pdf::PDFRenderer::Feature>(action->data().toInt());
    pdf::PDFRenderer::Features colorFeatures = pdf::PDFRenderer::getColorFeatures();

    if (colorFeatures.testFlag(affectedFeature) && checked)
    {
        features = features & ~colorFeatures;
    }

    features.setFlag(affectedFeature, checked);
    m_settings->setFeatures(features);
    updateRenderingOptionActions();
}

void PDFProgramController::performSaveAs()
{
    if (!askForWriteUnwrittenChanges())
    {
        return;
    }

    QFileInfo fileInfo(m_fileInfo.originalFileName);
    QString suggestedFileName = fileInfo.dir().absoluteFilePath(m_fileInfo.originalFileName);
    if (m_fileInfo.originalFileName.isEmpty() && !m_fileInfo.fileName.isEmpty())
    {
        // PDF Fire: a picture opened as a new document - "<name>.pdf" beside the picture
        suggestedFileName = QDir(m_fileInfo.path).absoluteFilePath(m_fileInfo.fileName);
    }
    QString saveFileName = QFileDialog::getSaveFileName(m_mainWindow, tr("Save As"), suggestedFileName, tr("Portable Document (*.pdf);;All files (*.*)"));
    if (!saveFileName.isEmpty())
    {
        saveDocument(saveFileName);
    }
}

void PDFProgramController::performSave()
{
    if (!askForWriteUnwrittenChanges())
    {
        return;
    }

    // PDF Fire: a new document has no file yet, the user must choose one
    if (m_fileInfo.originalFileName.isEmpty())
    {
        performSaveAs();
        return;
    }

    saveDocument(m_fileInfo.originalFileName);
}

bool PDFProgramController::askForWriteUnwrittenChanges()
{
    // Changes, which are held by a plugin (for example the edited page content),
    // are not a part of the document - they would be lost in the saved file.
    for (const auto& plugin : m_loadedPlugins)
    {
        if (!plugin.second->hasUnwrittenChanges())
        {
            continue;
        }

        QString title = tr("Save Document");
        QString message = tr("Changes made by the plugin '%1' have not been written to the document yet and they will not be saved. "
                             "Do you wish to write them to the document before it is saved?").arg(plugin.first.name);

        switch (QMessageBox::question(m_mainWindow, title, message, QMessageBox::Yes | QMessageBox::No | QMessageBox::Cancel, QMessageBox::Cancel))
        {
            case QMessageBox::Yes:
            {
                if (!plugin.second->writeUnwrittenChanges())
                {
                    return false;
                }
                break;
            }

            case QMessageBox::No:
                break;

            case QMessageBox::Cancel:
                return false;

            default:
                Q_ASSERT(false);
                break;
        }
    }

    return true;
}

void PDFProgramController::saveDocument(const QString& fileName)
{
    // PDF Fire: the document is always written as a whole, which invalidates every digital
    // signature it contains. The user must know about it before the signatures are lost.
    // PDF Fire: redaction marks, which were not applied, are only annotations - the
    // marked content is still in the document and it is saved with it.
    if (m_pdfDocument)
    {
        int redactionMarkCount = 0;
        pdf::PDFDocumentDataLoaderDecorator loader(m_pdfDocument.data());
        const size_t pageCount = m_pdfDocument->getCatalog()->getPageCount();
        for (size_t i = 0; i < pageCount; ++i)
        {
            for (const pdf::PDFObjectReference& annotationReference : m_pdfDocument->getCatalog()->getPage(i)->getAnnotations())
            {
                const pdf::PDFDictionary* dictionary = m_pdfDocument->getDictionaryFromObject(m_pdfDocument->getObjectByReference(annotationReference));
                if (dictionary && loader.readNameFromDictionary(dictionary, "Subtype") == "Redact")
                {
                    ++redactionMarkCount;
                }
            }
        }

        if (redactionMarkCount > 0)
        {
            const QString message = tr("This document contains %n redaction mark(s) which are not applied. "
                                       "The content under the marks is still in the document - it can be selected, copied and read.\n\n"
                                       "To remove it, use Protect > Apply Redactions, which saves a redacted copy.\n\n"
                                       "Save this document with the marks only?", nullptr, redactionMarkCount);
            if (QMessageBox::warning(m_mainWindow, tr("Redactions Are Not Applied"), message, QMessageBox::Save | QMessageBox::Cancel, QMessageBox::Cancel) != QMessageBox::Save)
            {
                return;
            }
        }
    }

    // The signatures are counted in the document itself - the list of the verified
    // signatures is empty, if the verification is turned off in the settings.
    int signatureCount = 0;
    if (m_pdfDocument && !m_isSignatureLossConfirmed)
    {
        const pdf::PDFForm form = pdf::PDFForm::parse(m_pdfDocument.data(), m_pdfDocument->getCatalog()->getFormObject());
        auto countSignature = [&signatureCount](const pdf::PDFFormField* field)
        {
            if (field->getFieldType() == pdf::PDFFormField::FieldType::Signature && !field->getValue().isNull())
            {
                ++signatureCount;
            }
        };
        form.apply(countSignature);
    }

    // A signed document is saved as an incremental update of the file it was read from:
    // the signed bytes are not touched, the changes are appended after them. So the
    // signatures stay valid (a validator reports, that the document was changed after
    // it was signed, which is true). Only if that is not possible, the document is
    // written as a whole, and the user is asked first.
    if (signatureCount > 0 && !m_fileInfo.absoluteFilePath.isEmpty())
    {
        QFile originalFile(m_fileInfo.absoluteFilePath);
        if (originalFile.open(QFile::ReadOnly))
        {
            const QByteArray originalData = originalFile.readAll();
            originalFile.close();

            updateFileWatcher(true);
            const pdf::PDFDocument* document = m_pdfDocument.data();
            const pdf::PDFOperationResult incrementalResult = runSaving([&fileName, &originalData, document]()
            {
                pdf::PDFDocumentWriter incrementalWriter(nullptr);
                return incrementalWriter.writeIncrementalUpdate(fileName, originalData, document);
            });
            if (incrementalResult)
            {
                if (m_undoRedoManager)
                {
                    m_undoRedoManager->setIsCurrentSaved(true);
                }

                updateFileInfo(fileName);
                updateTitle();

                if (m_recentFileManager && isRememberingDocuments())
                {
                    m_recentFileManager->addRecentFile(fileName);
                }

                updateFileWatcher();
                return;
            }
            updateFileWatcher();
        }
    }

    if (signatureCount > 0)
    {
        const bool isOriginalFileOverwritten = QFileInfo(fileName) == QFileInfo(m_fileInfo.originalFileName);
        const QString message = isOriginalFileOverwritten ? tr("This document contains %n digital signature(s). Saving rewrites the whole file, "
                                                               "so the signature(s) will no longer be valid and cannot be restored. "
                                                               "Use Save As to keep the signed original.\n\nSave anyway?", nullptr, signatureCount)
                                                          : tr("This document contains %n digital signature(s). The signature(s) will not be valid "
                                                               "in the saved copy. The original file is not changed.\n\nSave anyway?", nullptr, signatureCount);
        if (QMessageBox::warning(m_mainWindow, tr("Save Signed Document"), message, QMessageBox::Save | QMessageBox::Cancel, QMessageBox::Cancel) != QMessageBox::Save)
        {
            return;
        }

        m_isSignatureLossConfirmed = true;
    }

    updateFileWatcher(true);

    const pdf::PDFDocument* document = m_pdfDocument.data();
    pdf::PDFOperationResult result = runSaving([&fileName, document]()
    {
        pdf::PDFDocumentWriter writer(nullptr);
        return writer.write(fileName, document, true);
    });
    if (result)
    {
        if (m_undoRedoManager)
        {
            m_undoRedoManager->setIsCurrentSaved(true);
        }

        updateFileInfo(fileName);
        updateTitle();

        if (m_recentFileManager && isRememberingDocuments())
        {
            m_recentFileManager->addRecentFile(fileName);
        }
    }
    else
    {
        QMessageBox::critical(m_mainWindow, tr("Error"), result.getErrorMessage());
    }

    updateFileWatcher();
}

void PDFProgramController::savePageLayoutPerDocument()
{
    if (m_pdfDocument && !m_fileInfo.absoluteFilePath.isEmpty() && isRememberingDocuments())
    {
        QSettings settings(QSettings::IniFormat, QSettings::UserScope, QCoreApplication::organizationName(), QCoreApplication::applicationName());
        const pdf::PageLayout pageLayout = m_pdfWidget->getDrawWidgetProxy()->getPageLayout();
        settings.beginGroup("PageLayoutPerDocumentSettings");
        settings.setValue(m_fileInfo.absoluteFilePath, pdf::PDFPageLayoutUtils::convertPageLayoutToString(pageLayout));
        settings.endGroup();
    }
}

bool PDFProgramController::isFactorySettingsBeingRestored() const
{
    return m_isFactorySettingsBeingRestored;
}

bool PDFProgramController::getIsBusy() const
{
    return m_isBusy;
}

void PDFProgramController::setIsBusy(bool isBusy)
{
    m_isBusy = isBusy;
}

bool PDFProgramController::canClose() const
{
    // PDF Fire: never while the document is being written
    if (m_isSaving)
    {
        return false;
    }
    return !(m_futureWatcher && m_futureWatcher->isRunning()) || !m_isBusy;
}

pdf::PDFOperationResult PDFProgramController::runSaving(const std::function<pdf::PDFOperationResult()>& work)
{
    pdf::PDFOperationResult result(false);
    if (m_isSaving)
    {
        return result;
    }
    m_isSaving = true;

    // No cancel - a half-written file is worse than waiting
    QProgressDialog progress(tr("Saving the document... (a large document takes a moment)"), QString(), 0, 0, m_mainWindow);
    progress.setWindowTitle(tr("Saving"));
    progress.setWindowModality(Qt::ApplicationModal);
    progress.setCancelButton(nullptr);
    progress.setMinimumDuration(500);

    QEventLoop loop;
    QThread* thread = QThread::create([&result, &work]() { result = work(); });
    connect(thread, &QThread::finished, &loop, &QEventLoop::quit);
    QApplication::setOverrideCursor(Qt::BusyCursor);
    thread->start();

    // Painting and the desktop's "are you alive" checks go on, the clicks and keys wait
    // until the document is written (nothing may change the document meanwhile)
    loop.exec(QEventLoop::ExcludeUserInputEvents);

    thread->wait();
    delete thread;
    QApplication::restoreOverrideCursor();
    m_isSaving = false;
    return result;
}

bool PDFProgramController::askForSaveDocumentBeforeClose()
{
    if (!m_pdfDocument)
    {
        // Nothing to be done
        return true;
    }

    if (m_undoRedoManager && !m_undoRedoManager->isCurrentSaved())
    {
        QString title = tr("Save Document");
        QString message = tr("Do you wish to save modified document before it is closed?");
        switch (QMessageBox::question(m_mainWindow, title, message, QMessageBox::Yes | QMessageBox::No | QMessageBox::Cancel, QMessageBox::Cancel))
        {
            case QMessageBox::Yes:
            {
                performSave();
                return m_undoRedoManager->isCurrentSaved();
            }

            case QMessageBox::No:
                return true;

            case QMessageBox::Cancel:
                return false;

            default:
                Q_ASSERT(false);
                return true;
        }
    }

    return true;
}

QString PDFProgramController::getOriginalFileName() const
{
    return m_fileInfo.originalFileName;
}

pdf::PDFTextSelection PDFProgramController::getSelectedText() const
{
    return m_mainWindowInterface->getSelectedText();
}

QMainWindow* PDFProgramController::getMainWindow() const
{
    return m_mainWindow;
}

pdf::IPluginDataExchange::VoiceSettings PDFProgramController::getVoiceSettings() const
{
    VoiceSettings voiceSettings;

    const PDFViewerSettings::Settings& settings = m_settings->getSettings();
    voiceSettings.directory = m_settings->getDirectory();
    voiceSettings.voiceName = settings.m_speechVoice;
    voiceSettings.pitch = settings.m_speechPitch;
    voiceSettings.rate = settings.m_speechRate;
    voiceSettings.volume = settings.m_speechVolume;

    return voiceSettings;
}

void PDFProgramController::onActionRotateRightTriggered()
{
    m_pdfWidget->getDrawWidgetProxy()->performOperation(pdf::PDFDrawWidgetProxy::RotateRight);
}

void PDFProgramController::onActionRotateLeftTriggered()
{
    m_pdfWidget->getDrawWidgetProxy()->performOperation(pdf::PDFDrawWidgetProxy::RotateLeft);
}


void PDFProgramController::onActionPropertiesTriggered()
{
    Q_ASSERT(m_pdfDocument);

    PDFDocumentPropertiesDialog documentPropertiesDialog(m_pdfDocument.data(), &m_fileInfo, m_mainWindow);
    const int dialogResult = documentPropertiesDialog.exec();
    if (documentPropertiesDialog.isUnlockRequested())
    {
        // PDF Fire: "Enter Permissions Password" on the Overview page
        onActionUnlockPermissionsTriggered();
        return;
    }
    if (dialogResult == QDialog::Accepted && documentPropertiesDialog.isXMPMetadataModified())
    {
        pdf::PDFDocumentModifier modifier(m_pdfDocument.data());
        pdf::PDFDocumentBuilder* builder = modifier.getBuilder();
        builder->setCatalogMetadata(documentPropertiesDialog.getXMPMetadata());

        modifier.markReset();
        if (modifier.finalize())
        {
            pdf::PDFModifiedDocument document(modifier.getDocument(), m_optionalContentActivity, modifier.getFlags());
            onDocumentModified(qMove(document));
        }
    }
}

void PDFProgramController::onActionAboutTriggered()
{
    PDFAboutDialog dialog(m_mainWindow);
    dialog.exec();
}

void PDFProgramController::onActionSendByEMailTriggered()
{
    Q_ASSERT(m_pdfDocument);

    QString subject = m_pdfDocument->getInfo()->title;
    if (subject.isEmpty())
    {
        subject = m_fileInfo.fileName;
    }

    // PDF Fire: the document is sent through a mail server set in PDF Fire - opening the
    // mail client of the system fails, where no client is installed or configured. The
    // document is sent as it is now, with the changes which are not saved yet.
    {
        QBuffer buffer;
        buffer.open(QBuffer::WriteOnly);
        pdf::PDFDocumentWriter writer(nullptr);
        const pdf::PDFOperationResult writeResult = writer.write(&buffer, m_pdfDocument.data());
        if (!writeResult)
        {
            QMessageBox::critical(m_mainWindow, tr("Error"), writeResult.getErrorMessage());
            return;
        }

        const QString attachmentName = m_fileInfo.fileName.isEmpty() ? tr("document.pdf") : m_fileInfo.fileName;
        PDFFireEmailDialog dialog(buffer.data(), attachmentName, subject, m_mainWindow);
        dialog.exec();
        return;
    }

    if (!PDFSendMail::sendMail(m_mainWindow, subject, m_fileInfo.originalFileName))
    {
        QMessageBox::critical(m_mainWindow, tr("Error"), tr("Error while starting email client occured!"));
    }
}

void PDFProgramController::onActionRenderToImagesTriggered()
{
    PDFRenderToImagesDialog dialog(m_pdfDocument.data(), m_pdfWidget->getDrawWidgetProxy(), m_progress, m_mainWindow);
    dialog.exec();
}

void PDFProgramController::onActionOptimizeTriggered()
{
    PDFOptimizeDocumentDialog dialog(m_pdfDocument.data(), m_mainWindow);

    if (dialog.exec() == QDialog::Accepted)
    {
        pdf::PDFDocumentPointer pointer(new pdf::PDFDocument(dialog.takeOptimizedDocument()));
        pdf::PDFModifiedDocument document(qMove(pointer), m_optionalContentActivity, pdf::PDFModifiedDocument::ModificationFlags(pdf::PDFModifiedDocument::Reset | pdf::PDFModifiedDocument::PreserveUndoRedo));
        onDocumentModified(qMove(document));
    }
}

void PDFProgramController::onActionOptimizeImagesTriggered()
{
    PDFOptimizeImagesDialog dialog(m_pdfDocument.data(), m_progress, m_mainWindow);

    if (dialog.exec() == QDialog::Accepted)
    {
        pdf::PDFDocumentPointer pointer(new pdf::PDFDocument(dialog.takeOptimizedDocument()));
        pdf::PDFModifiedDocument document(qMove(pointer), m_optionalContentActivity, pdf::PDFModifiedDocument::ModificationFlags(pdf::PDFModifiedDocument::Reset | pdf::PDFModifiedDocument::PreserveUndoRedo));
        onDocumentModified(qMove(document));
    }
}

void PDFProgramController::onActionSanitizeTriggered()
{
    PDFSanitizeDocumentDialog dialog(m_pdfDocument.data(), m_mainWindow);

    if (dialog.exec() == QDialog::Accepted)
    {
        pdf::PDFDocumentPointer pointer(new pdf::PDFDocument(dialog.takeSanitizedDocument()));
        pdf::PDFModifiedDocument document(qMove(pointer), m_optionalContentActivity, pdf::PDFModifiedDocument::ModificationFlags(pdf::PDFModifiedDocument::Reset | pdf::PDFModifiedDocument::PreserveUndoRedo));
        onDocumentModified(qMove(document));
    }
}

void PDFProgramController::onActionRemoveExternalLinksTriggered()
{
    if (!m_pdfDocument)
    {
        return;
    }

    pdf::PDFDocumentModifier modifier(m_pdfDocument.data());
    pdf::PDFDocumentBuilder* builder = modifier.getBuilder();
    builder->flattenPageTree();

    const pdf::PDFObjectStorage* storage = builder->getStorage();
    pdf::PDFDocumentDataLoaderDecorator loader(storage);

    std::vector<std::pair<pdf::PDFObjectReference, pdf::PDFObjectReference>> annotationsToRemove;
    std::vector<pdf::PDFObjectReference> pageReferences = builder->getPages();

    for (const pdf::PDFObjectReference pageReference : pageReferences)
    {
        const pdf::PDFObject& pageObject = storage->getObjectByReference(pageReference);
        const pdf::PDFDictionary* pageDictionary = storage->getDictionaryFromObject(pageObject);
        if (!pageDictionary)
        {
            continue;
        }

        std::vector<pdf::PDFObjectReference> annotationReferences = loader.readReferenceArrayFromDictionary(pageDictionary, "Annots");
        for (const pdf::PDFObjectReference& annotationReference : annotationReferences)
        {
            pdf::PDFAnnotationPtr annotation = pdf::PDFAnnotation::parse(storage, annotationReference);
            if (pdf::PDFAnnotation::isExternalLinkAnnotation(annotation.data()))
            {
                annotationsToRemove.emplace_back(pageReference, annotationReference);
            }
        }
    }

    if (annotationsToRemove.empty())
    {
        QMessageBox::information(m_mainWindow, QApplication::applicationDisplayName(), tr("No external link annotations found."));
        m_mainWindowInterface->setStatusBarMessage(tr("No external link annotations found."), 4000);
        return;
    }

    for (const auto& item : annotationsToRemove)
    {
        builder->removeAnnotation(item.first, item.second);
    }
    modifier.markAnnotationsChanged();

    if (modifier.finalize())
    {
        pdf::PDFModifiedDocument document(modifier.getDocument(), m_optionalContentActivity, modifier.getFlags());
        onDocumentModified(qMove(document));
    }

    QMessageBox::information(m_mainWindow, QApplication::applicationDisplayName(),
                             tr("External link annotations removed: %1.").arg(annotationsToRemove.size()));
    m_mainWindowInterface->setStatusBarMessage(tr("External link annotations removed: %1.").arg(annotationsToRemove.size()), 4000);
}

void PDFProgramController::onActionPageGeometryTriggered()
{
    if (!m_pdfDocument)
    {
        return;
    }

    pdf::PDFPageGeometryDialog dialog(m_mainWindow);
    dialog.setPageCount(m_pdfDocument->getCatalog()->getPageCount());

    std::vector<pdf::PDFInteger> currentPages = m_pdfWidget->getDrawWidget()->getCurrentPages();
    if (!currentPages.empty())
    {
        pdf::PDFPageGeometrySettings settings = dialog.getSettings();
        settings.pageRange = QString::number(currentPages.front() + 1);
        dialog.setSettings(settings);
    }

    if (dialog.exec() == QDialog::Accepted)
    {
        pdf::PDFDocument updatedDocument = *m_pdfDocument;
        pdf::PDFModifiedDocument::ModificationFlags flags;
        const pdf::PDFOperationResult result = pdf::PDFPageGeometry::apply(&updatedDocument, dialog.getSettings(), &flags);
        if (!result)
        {
            QMessageBox::critical(m_mainWindow, tr("Error"), result.getErrorMessage());
            return;
        }

        if (updatedDocument != *m_pdfDocument)
        {
            pdf::PDFDocumentPointer pointer(new pdf::PDFDocument(std::move(updatedDocument)));
            onDocumentModified(pdf::PDFModifiedDocument(std::move(pointer), m_optionalContentActivity, flags));
        }
    }
}

void PDFProgramController::onActionCreateBitonalDocumentTriggered()
{
    auto cms = m_CMSManager->getCurrentCMS();
    PDFCreateBitonalDocumentDialog dialog(m_pdfDocument.data(), m_pdfWidget->getDrawWidgetProxy(), cms.data(), m_progress, m_mainWindow);

    if (dialog.exec() == QDialog::Accepted)
    {
        pdf::PDFDocumentPointer pointer(new pdf::PDFDocument(dialog.takeBitonaldDocument()));
        pdf::PDFModifiedDocument document(qMove(pointer), m_optionalContentActivity, pdf::PDFModifiedDocument::ModificationFlags(pdf::PDFModifiedDocument::Reset | pdf::PDFModifiedDocument::PreserveUndoRedo));
        onDocumentModified(qMove(document));
    }
}

void PDFProgramController::onActionUnlockPermissionsTriggered()
{
    // PDF Fire: a document protected by its author (a permissions password, no password
    // to open it, or an open password, which is not the permissions password) is opened
    // with restrictions. The permissions password lifts them - as Acrobat asks for it.
    if (!m_pdfDocument)
    {
        return;
    }

    const pdf::PDFSecurityHandler* securityHandler = m_pdfDocument->getStorage().getSecurityHandler();
    if (!pdf::PDFFirePermissions::getProtectionSummary(m_pdfDocument.data()).canUnlock)
    {
        return;
    }

    int attempt = 0;
    auto queryPassword = [this, &attempt](bool* ok)
    {
        const QString label = (attempt++ == 0) ? tr("The author of this document restricted what may be done with it.\n"
                                                    "Enter the permissions password to unlock the greyed-out tools:")
                                                 : tr("That is not the permissions password of this document. Try again:");
        return QInputDialog::getText(m_mainWindow, tr("Enter Permissions Password"), label, QLineEdit::Password, QString(), ok);
    };

    pdf::PDFSecurityHandlerPointer clonedSecurityHandler(securityHandler->clone());
    const pdf::PDFSecurityHandler::AuthorizationResult authorizationResult = clonedSecurityHandler->authenticate(queryPassword, true);
    if (authorizationResult != pdf::PDFSecurityHandler::AuthorizationResult::OwnerAuthorized)
    {
        // Cancelled by the user
        return;
    }

    pdf::PDFObjectStorage storage = m_pdfDocument->getStorage();
    storage.setSecurityHandler(qMove(clonedSecurityHandler));

    pdf::PDFDocumentPointer pointer(new pdf::PDFDocument(qMove(storage), m_pdfDocument->getInfo()->version, QByteArray()));
    // A reset (keeping the view and the undo history), so every tool and plugin
    // checks the permissions again - many of them do it only on a reset
    const pdf::PDFModifiedDocument::ModificationFlags flags(pdf::PDFModifiedDocument::Authorization | pdf::PDFModifiedDocument::Reset |
                                                            pdf::PDFModifiedDocument::PreserveUndoRedo | pdf::PDFModifiedDocument::PreserveView);
    pdf::PDFModifiedDocument document(qMove(pointer), m_optionalContentActivity, flags);
    onDocumentModified(qMove(document));
    updateTitle();
    m_mainWindowInterface->setStatusBarMessage(tr("The document is unlocked - every tool is available. Saving keeps its protection."), 8000);
}

void PDFProgramController::onActionEncryptionTriggered()
{
    auto queryPassword = [this](bool* ok)
    {
        QString result;
        *ok = false;
        onQueryPasswordRequest(&result, ok);
        return result;
    };

    // Check that we have owner access to the document
    const pdf::PDFSecurityHandler* securityHandler =  m_pdfDocument->getStorage().getSecurityHandler();
    pdf::PDFSecurityHandler::AuthorizationResult authorizationResult = securityHandler->getAuthorizationResult();
    if (authorizationResult != pdf::PDFSecurityHandler::AuthorizationResult::OwnerAuthorized &&
        authorizationResult != pdf::PDFSecurityHandler::AuthorizationResult::NoAuthorizationRequired)
    {
        // Jakub Melka: we must authorize as owner, otherwise we can't continue,
        // because we don't have sufficient permissions.
        pdf::PDFSecurityHandlerPointer clonedSecurityHandler(securityHandler->clone());
        authorizationResult = clonedSecurityHandler->authenticate(queryPassword, true);

        if (authorizationResult != pdf::PDFSecurityHandler::AuthorizationResult::OwnerAuthorized)
        {
            QMessageBox::critical(m_mainWindow, QApplication::applicationDisplayName(), tr("Permission to change document security is denied."));
            return;
        }

        pdf::PDFObjectStorage storage = m_pdfDocument->getStorage();
        storage.setSecurityHandler(qMove(clonedSecurityHandler));

        pdf::PDFDocumentPointer pointer(new pdf::PDFDocument(qMove(storage), m_pdfDocument->getInfo()->version, QByteArray()));
        pdf::PDFModifiedDocument document(qMove(pointer), m_optionalContentActivity, pdf::PDFModifiedDocument::Authorization);
        onDocumentModified(qMove(document));
    }

    // PDF Fire: an encrypted document must have an identifier, and the identifier is
    // a part of the encryption key - a new one is created, if the document has none.
    QByteArray documentId = m_pdfDocument->getIdPart(0);
    const bool isDocumentIdMissing = documentId.isEmpty();
    if (isDocumentIdMissing)
    {
        documentId = pdf::PDFDocumentBuilder::createDocumentId();
    }

    PDFEncryptionSettingsDialog dialog(documentId, m_mainWindow);
    if (dialog.exec() == QDialog::Accepted)
    {
        pdf::PDFSecurityHandlerPointer updatedSecurityHandler = dialog.getUpdatedSecurityHandler();

        if (!updatedSecurityHandler)
        {
            QMessageBox::critical(m_mainWindow, QApplication::applicationDisplayName(), tr("Failed to create security handler."));
            return;
        }

        // Jakub Melka: If we changed encryption (password), recheck, that user doesn't
        // forgot (or accidentally entered wrong) password. So, we require owner authentization
        // to continue.
        switch (updatedSecurityHandler->getMode())
        {
            case pdf::EncryptionMode::Standard:
            {
                if (updatedSecurityHandler->authenticate(queryPassword, true) != pdf::PDFSecurityHandler::AuthorizationResult::OwnerAuthorized)
                {
                    QMessageBox::critical(m_mainWindow, QApplication::applicationDisplayName(), tr("Reauthorization is required to change document encryption."));
                    return;
                }

                break;
            }

            case pdf::EncryptionMode::PublicKey:
            {
                if (updatedSecurityHandler->authenticate(queryPassword, false) != pdf::PDFSecurityHandler::AuthorizationResult::UserAuthorized)
                {
                    QMessageBox::critical(m_mainWindow, QApplication::applicationDisplayName(), tr("Reauthorization is required to change document encryption."));
                    return;
                }

                break;
            }

            case pdf::EncryptionMode::None:
                break;

            default:
                Q_ASSERT(false);
                break;
        }

        pdf::PDFDocumentBuilder builder(m_pdfDocument.data());
        if (isDocumentIdMissing && updatedSecurityHandler->getMode() != pdf::EncryptionMode::None)
        {
            builder.setDocumentId(documentId);
        }
        builder.setSecurityHandler(qMove(updatedSecurityHandler));

        pdf::PDFDocumentPointer pointer(new pdf::PDFDocument(builder.build()));
        pdf::PDFModifiedDocument document(qMove(pointer), m_optionalContentActivity, pdf::PDFModifiedDocument::Reset);
        onDocumentModified(qMove(document));
    }
}

void PDFProgramController::onActionFitPageTriggered()
{
    m_pdfWidget->getDrawWidgetProxy()->performOperation(pdf::PDFDrawWidgetProxy::ZoomFit);
}

void PDFProgramController::onActionFitWidthTriggered()
{
    m_pdfWidget->getDrawWidgetProxy()->performOperation(pdf::PDFDrawWidgetProxy::ZoomFitWidth);
}

void PDFProgramController::onActionFitHeightTriggered()
{
    m_pdfWidget->getDrawWidgetProxy()->performOperation(pdf::PDFDrawWidgetProxy::ZoomFitHeight);
}

void PDFProgramController::onActionRenderingErrorsTriggered()
{
    pdf::PDFRenderingErrorsWidget renderingErrorsDialog(m_mainWindow, m_pdfWidget);
    renderingErrorsDialog.exec();
}

void PDFProgramController::updateMagnifierToolSettings()
{
    if (m_toolManager)
    {
        pdf::PDFMagnifierTool* magnifierTool = m_toolManager->getMagnifierTool();
        magnifierTool->setMagnifierSize(pdf::PDFWidgetUtils::scaleDPI_x(m_mainWindow, m_settings->getSettings().m_magnifierSize));
        magnifierTool->setMagnifierZoom(m_settings->getSettings().m_magnifierZoom);
    }
}

void PDFProgramController::updateUndoRedoSettings()
{
    if (m_undoRedoManager)
    {
        const PDFViewerSettings::Settings& settings = m_settings->getSettings();
        m_undoRedoManager->setMaximumSteps(settings.m_maximumUndoSteps, settings.m_maximumRedoSteps);
    }
}

void PDFProgramController::updateUndoRedoActions()
{
    if (m_undoRedoManager)
    {
        // Jakub Melka: while a page content scene of a plugin is active, the plugin has
        // its own undo history bound to the same shortcuts. The document undo/redo is
        // turned off, so the shortcuts are not ambiguous and the document is not changed
        // behind the back of the editor.
        const bool isSceneActive = m_pdfWidget && m_pdfWidget->isAnySceneActive(nullptr);
        const bool isBusy = (m_futureWatcher && m_futureWatcher->isRunning()) || m_isBusy || isSceneActive;
        const bool canUndo = !isBusy && m_undoRedoManager->canUndo();
        const bool canRedo = !isBusy && m_undoRedoManager->canRedo();

        m_actionManager->setEnabled(PDFActionManager::Undo, canUndo);
        m_actionManager->setEnabled(PDFActionManager::Redo, canRedo);
    }
    else
    {
        m_actionManager->setEnabled(PDFActionManager::Undo, false);
        m_actionManager->setEnabled(PDFActionManager::Redo, false);
    }
}

void PDFProgramController::onQueryPasswordRequest(QString* password, bool* ok)
{
    *password = QInputDialog::getText(m_mainWindow, tr("Encrypted document"), tr("Enter password to access document content"), QLineEdit::Password, QString(), ok);
}

void PDFProgramController::onActionPageLayoutSinglePageTriggered()
{
    setPageLayout(pdf::PageLayout::SinglePage);
}

void PDFProgramController::onActionPageLayoutContinuousTriggered()
{
    setPageLayout(pdf::PageLayout::OneColumn);
}

void PDFProgramController::onActionPageLayoutTwoPagesTriggered()
{
    setPageLayout(m_actionManager->getAction(PDFActionManager::PageLayoutFirstPageOnRightSide)->isChecked() ? pdf::PageLayout::TwoPagesRight : pdf::PageLayout::TwoPagesLeft);
}

void PDFProgramController::onActionPageLayoutTwoColumnsTriggered()
{
    setPageLayout(m_actionManager->getAction(PDFActionManager::PageLayoutFirstPageOnRightSide)->isChecked() ? pdf::PageLayout::TwoColumnRight : pdf::PageLayout::TwoColumnLeft);
}

void PDFProgramController::onActionFullscreenModeTriggered(bool checked)
{
    if (checked)
    {
        enterFullscreenMode();
    }
    else
    {
        leaveFullscreenMode();
    }
}

void PDFProgramController::onActionFirstPageOnRightSideTriggered()
{
    switch (m_pdfWidget->getDrawWidgetProxy()->getPageLayout())
    {
        case pdf::PageLayout::SinglePage:
        case pdf::PageLayout::OneColumn:
            break;

        case pdf::PageLayout::TwoColumnLeft:
        case pdf::PageLayout::TwoColumnRight:
            onActionPageLayoutTwoColumnsTriggered();
            break;

        case pdf::PageLayout::TwoPagesLeft:
        case pdf::PageLayout::TwoPagesRight:
            onActionPageLayoutTwoPagesTriggered();
            break;

        default:
            Q_ASSERT(false);
    }
}

void PDFProgramController::onActionFindTriggered()
{
    if (m_toolManager)
    {
        m_toolManager->setActiveTool(m_toolManager->getFindTextTool());
    }
}

void PDFProgramController::readSettings(Settings settingsFlags)
{
    QSettings settings(QSettings::IniFormat, QSettings::UserScope, QCoreApplication::organizationName(), QCoreApplication::applicationName());

    if (settingsFlags.testFlag(WindowSettings))
    {
        QByteArray geometry = settings.value("geometry", QByteArray()).toByteArray();
        if (geometry.isEmpty())
        {
            QRect availableGeometry = QApplication::primaryScreen()->availableGeometry();
            QRect windowRect(0, 0, availableGeometry.width() / 2, availableGeometry.height() / 2);
            windowRect = windowRect.translated(availableGeometry.center() - windowRect.center());
            m_mainWindow->setGeometry(windowRect);
        }
        else
        {
            m_mainWindow->restoreGeometry(geometry);
        }

        QByteArray state = settings.value("windowState", QByteArray()).toByteArray();
        if (!state.isEmpty())
        {
            m_mainWindow->restoreState(state);
        }
    }

    if (settingsFlags.testFlag(GeneralSettings))
    {
        m_settings->readSettings(settings, m_CMSManager->getDefaultSettings());
        m_CMSManager->setSettings(m_settings->getColorManagementSystemSettings());

        if (m_textToSpeech)
        {
            m_textToSpeech->setSettings(m_settings);
        }

        if (m_formManager)
        {
            m_formManager->setAppearanceFlags(m_settings->getSettings().m_formAppearanceFlags);
        }

        updateBookmarkSettings();
    }

    if (settingsFlags.testFlag(PluginsSettings))
    {
        // Load allowed plugins
        settings.beginGroup("Plugins");
        m_loadAllPlugins = !settings.contains("EnabledPlugins");
        m_enabledPlugins = settings.value("EnabledPlugins").toStringList();
        settings.endGroup();
    }

    // Load action shortcuts
    if (settingsFlags.testFlag(ActionSettings))
    {
        settings.beginGroup("Actions");
        for (QAction* action : m_actionManager->getActions())
        {
            QString name = action->objectName();
            if (!name.isEmpty() && settings.contains(name))
            {
                QKeySequence sequence = QKeySequence::fromString(settings.value(name, action->shortcut().toString(QKeySequence::PortableText)).toString(), QKeySequence::PortableText);
                action->setShortcut(sequence);
            }
        }
        settings.endGroup();
    }

    if (settingsFlags.testFlag(RecentFileSettings) && m_recentFileManager)
    {
        // Load recent files
        settings.beginGroup("RecentFiles");
        m_recentFileManager->setRecentFilesLimit(settings.value("MaximumRecentFilesCount", PDFRecentFileManager::getDefaultRecentFiles()).toInt());
        m_recentFileManager->setRecentFiles(settings.value("RecentFileList", QStringList()).toStringList());
        settings.endGroup();
    }

    if (settingsFlags.testFlag(CertificateSettings))
    {
        // Load trusted certificates
        m_certificateStore.loadDefaultUserCertificates();
    }
}

void PDFProgramController::setPageLayout(pdf::PageLayout pageLayout)
{
    m_pdfWidget->getDrawWidgetProxy()->setPageLayout(pageLayout);
}

void PDFProgramController::updateActionsAvailability()
{
    const bool isBusy = (m_futureWatcher && m_futureWatcher->isRunning()) || m_isBusy;
    const bool hasDocument = m_pdfDocument != nullptr;
    const bool hasValidDocument = !isBusy && hasDocument;
    bool canPrint = false;
    bool canModify = false;
    if (m_pdfDocument)
    {
        const pdf::PDFObjectStorage& storage = m_pdfDocument->getStorage();
        const pdf::PDFSecurityHandler* securityHandler = storage.getSecurityHandler();
        canPrint = securityHandler->isAllowed(pdf::PDFSecurityHandler::Permission::PrintLowResolution) ||
                   securityHandler->isAllowed(pdf::PDFSecurityHandler::Permission::PrintHighResolution);
        canModify = pdf::PDFFirePermissions::canAssemblePages(m_pdfDocument.data());
    }

    m_actionManager->setEnabled(PDFActionManager::Open, !isBusy);
    m_actionManager->setEnabled(PDFActionManager::Close, hasValidDocument);
    m_actionManager->setEnabled(PDFActionManager::Quit, !isBusy);
    m_actionManager->setEnabled(PDFActionManager::Options, !isBusy);
    m_actionManager->setEnabled(PDFActionManager::ResetToFactorySettings, !isBusy);
    m_actionManager->setEnabled(PDFActionManager::About, !isBusy);
    m_actionManager->setEnabled(PDFActionManager::FitPage, hasValidDocument);
    m_actionManager->setEnabled(PDFActionManager::FitWidth, hasValidDocument);
    m_actionManager->setEnabled(PDFActionManager::FitHeight, hasValidDocument);
    m_actionManager->setEnabled(PDFActionManager::ShowRenderingErrors, hasValidDocument);
    m_actionManager->setEnabled(PDFActionManager::Find, hasValidDocument);
    m_actionManager->setEnabled(PDFActionManager::Print, hasValidDocument && canPrint);
    m_actionManager->setEnabled(PDFActionManager::RenderToImages, hasValidDocument && canPrint);
    // PDF Fire: these change the document - not on a protected or certified document
    const bool canModifyContent = hasDocument && pdf::PDFFirePermissions::canModifyContent(m_pdfDocument.data());
    m_actionManager->setEnabled(PDFActionManager::Optimize, hasValidDocument && canModifyContent);
    m_actionManager->setEnabled(PDFActionManager::OptimizeImages, hasValidDocument && canModifyContent);
    m_actionManager->setEnabled(PDFActionManager::Sanitize, hasValidDocument && canModifyContent);
    m_actionManager->setEnabled(PDFActionManager::RemoveExternalLinks, hasValidDocument && canModifyContent);
    m_actionManager->setEnabled(PDFActionManager::PageGeometry, hasValidDocument && canModify);
    m_actionManager->setEnabled(PDFActionManager::CreateBitonalDocument, hasValidDocument && canModifyContent);
    // PDF Fire: only the owner (the document opened with the owner password, or a
    // document without security) may change the security - otherwise anybody could
    // remove the restrictions
    m_actionManager->setEnabled(PDFActionManager::Encryption, hasValidDocument && pdf::PDFFirePermissions::canChangeSecurity(m_pdfDocument.data()));
    // PDF Fire: a document protected by its author can be unlocked by its permissions password
    m_actionManager->setEnabled(PDFActionManager::UnlockPermissions, hasValidDocument && pdf::PDFFirePermissions::getProtectionSummary(m_pdfDocument.data()).canUnlock);
    m_actionManager->setEnabled(PDFActionManager::Save, hasValidDocument);
    m_actionManager->setEnabled(PDFActionManager::SaveAs, hasValidDocument);
    m_actionManager->setEnabled(PDFActionManager::Properties, hasDocument);
    m_actionManager->setEnabled(PDFActionManager::SendByMail, hasDocument);
    m_actionManager->setEnabled(PDFActionManager::FullscreenMode, hasValidDocument);
    m_mainWindow->setEnabled(!isBusy);
    updateUndoRedoActions();
}

void PDFProgramController::onViewerSettingsChanged()
{
    m_pdfWidget->updateRenderer(m_settings->getRendererEngine());
    m_pdfWidget->updateCacheLimits(qsizetype(m_settings->getCompiledPageCacheLimit() * 1024LL), m_settings->getThumbnailsCacheLimit(), m_settings->getFontCacheLimit(), m_settings->getInstancedFontCacheLimit());
    m_pdfWidget->setSmoothWheelScrolling(m_settings->getSettings().m_smoothWheelScrolling);
    m_pdfWidget->setWheelScrollSpeed(m_settings->getSettings().m_wheelScrollHorizontalSpeedPercent, m_settings->getSettings().m_wheelScrollVerticalSpeedPercent);
    m_pdfWidget->getDrawWidgetProxy()->setFeatures(m_settings->getFeatures());
    m_pdfWidget->getDrawWidgetProxy()->setPreferredMeshResolutionRatio(m_settings->getPreferredMeshResolutionRatio());
    m_pdfWidget->getDrawWidgetProxy()->setMinimalMeshResolutionRatio(m_settings->getMinimalMeshResolutionRatio());
    m_pdfWidget->getDrawWidgetProxy()->setColorTolerance(m_settings->getColorTolerance());
    m_annotationManager->setFeatures(m_settings->getFeatures());
    m_annotationManager->setMeshQualitySettings(m_pdfWidget->getDrawWidgetProxy()->getMeshQualitySettings());
    pdf::PDFExecutionPolicy::setStrategy(m_settings->getMultithreadingStrategy());
    pdf::PDFAuthorSettings::setAuthorName(m_settings->getSettings().m_authorNameMode, m_settings->getSettings().m_customAuthorName);

    updateRenderingOptionActions();
}

void PDFProgramController::onColorManagementSystemChanged()
{
    m_settings->setColorManagementSystemSettings(m_CMSManager->getSettings());
}

void PDFProgramController::onFileChanged(const QString& fileName)
{
    QAction* autoRefreshDocumentAction = m_actionManager->getAction(PDFActionManager::AutomaticDocumentRefresh);

    if (!autoRefreshDocumentAction || // We do not have action
        !autoRefreshDocumentAction->isChecked() || // Auto refresh is not enabled
        m_fileInfo.originalFileName != fileName) // File is different
    {
        return;
    }

    if (m_undoRedoManager && !m_undoRedoManager->isCurrentSaved())
    {
        // If document is modified, we do not reload it
        return;
    }

    QFile file(fileName);
    if (file.open(QFile::ReadOnly))
    {
        QByteArray data = file.readAll();
        file.close();

        QByteArray hash = pdf::PDFDocumentReader::hash(data);
        if (m_pdfDocument && m_pdfDocument->getSourceDataHash() != hash)
        {
            auto queryPassword = [](bool* ok)
            {
                *ok = false;
                return QString();
            };

            // Try to open a new document
            pdf::PDFDocumentReader reader(m_progress, qMove(queryPassword), true, false);
            pdf::PDFDocument document = reader.readFromFile(fileName);

            if (reader.getReadingResult() == pdf::PDFDocumentReader::Result::OK)
            {
                pdf::PDFDocumentPointer pointer(new pdf::PDFDocument(std::move(document)));
                pdf::PDFModifiedDocument modifiedDocument(std::move(pointer), m_optionalContentActivity, pdf::PDFModifiedDocument::ModificationFlags(pdf::PDFModifiedDocument::Reset | pdf::PDFModifiedDocument::PreserveView));
                onDocumentModified(std::move(modifiedDocument));
                m_undoRedoManager->setIsCurrentSaved();
            }
        }
    }
}

void PDFProgramController::onBookmarkActivated(int index, PDFBookmarkManager::Bookmark bookmark)
{
    Q_UNUSED(index);

    m_pdfWidget->getDrawWidgetProxy()->goToPage(bookmark.pageIndex);
}

void PDFProgramController::updateFileInfo(const QString& fileName)
{
    QFileInfo fileInfo(fileName);
    m_fileInfo.originalFileName = fileName;
    m_fileInfo.fileName = fileInfo.fileName();
    m_fileInfo.path = fileInfo.path();
    m_fileInfo.fileSize = fileInfo.size();
    m_fileInfo.writable = fileInfo.isWritable();
    m_fileInfo.creationTime = fileInfo.birthTime();
    m_fileInfo.lastModifiedTime = fileInfo.lastModified();
    m_fileInfo.lastReadTime = fileInfo.lastRead();
    m_fileInfo.absoluteFilePath = fileInfo.absoluteFilePath();

    updateFileWatcher(false);
}

void PDFProgramController::updateFileWatcher(bool forceDisable)
{
    QStringList oldFiles = m_fileWatcher.files();
    QStringList newFiles;

    QAction* action = m_actionManager->getAction(PDFActionManager::AutomaticDocumentRefresh);
    if (!forceDisable && !m_fileInfo.absoluteFilePath.isEmpty() && action && action->isChecked())
    {
        newFiles << m_fileInfo.absoluteFilePath;
    }

    if (oldFiles != newFiles)
    {
        m_fileWatcher.removePaths(oldFiles);
        m_fileWatcher.addPaths(newFiles);
    }
}

void PDFProgramController::openDocument(const QString& fileName)
{
    // PDF Fire: a picture (a scanned TIFF) is opened as a new PDF document, which is not saved yet
    if (pdf::PDFFirePageOrganizer::isSupportedImageFile(fileName))
    {
        m_isReloadRequested = false;
        openImageAsDocument(fileName);
        return;
    }

    // PDF Fire: a document, which is open in a tab, is shown; another one is opened
    // in a new tab (the shown document stays open in its tab)
    const QString absoluteFilePath = QFileInfo(fileName).absoluteFilePath();
    const bool isReload = m_isReloadRequested;
    m_isReloadRequested = false;
    for (int i = 0; i < int(m_tabs.size()); ++i)
    {
        if (i != m_currentTab && m_tabs[i].fileInfo.absoluteFilePath == absoluteFilePath && m_tabs[i].document)
        {
            switchToDocumentTab(i);
            if (!isReload)
            {
                return;
            }
            break;
        }
    }
    const bool isOpenHere = m_pdfDocument && m_fileInfo.absoluteFilePath == absoluteFilePath;
    if (isOpenHere && !isReload)
    {
        return;
    }
    // A reloaded document stays in its tab; another one gets a new tab
    if (!isOpenHere)
    {
        prepareNewDocumentTab();
    }

    // First close old document
    closeDocument();

    updateFileInfo(fileName);

    QApplication::setOverrideCursor(Qt::WaitCursor);
    auto readDocument = [this, fileName]() -> AsyncReadingResult
    {
        AsyncReadingResult result;

        auto queryPassword = [this](bool* ok)
        {
            QString result;
            *ok = false;
            Q_EMIT queryPasswordRequest(&result, ok);
            return result;
        };

        // Try to open a new document
        pdf::PDFDocumentReader reader(m_progress, qMove(queryPassword), true, false);
        pdf::PDFDocument document = reader.readFromFile(fileName);

        result.errorMessage = reader.getErrorMessage();
        result.result = reader.getReadingResult();
        if (result.result == pdf::PDFDocumentReader::Result::OK)
        {
            // Verify signatures
            pdf::PDFSignatureHandler::Parameters parameters;
            parameters.store = &m_certificateStore;
            parameters.dss = &document.getCatalog()->getDocumentSecurityStore();
            parameters.enableVerification = m_settings->getSettings().m_signatureVerificationEnabled;
            parameters.ignoreExpirationDate = m_settings->getSettings().m_signatureIgnoreCertificateValidityTime;
            parameters.useSystemCertificateStore = m_settings->getSettings().m_signatureUseSystemStore;

            pdf::PDFForm form = pdf::PDFForm::parse(&document, document.getCatalog()->getFormObject());
            result.signatures = pdf::PDFSignatureHandler::verifySignatures(form, reader.getSource(), parameters);
            result.document.reset(new pdf::PDFDocument(qMove(document)));
        }

        return result;
    };
    m_future = QtConcurrent::run(readDocument);
    m_futureWatcher = new QFutureWatcher<AsyncReadingResult>();
    connect(m_futureWatcher, &QFutureWatcher<AsyncReadingResult>::finished, this, &PDFProgramController::onDocumentReadingFinished);
    m_futureWatcher->setFuture(m_future);
    updateActionsAvailability();
}

void PDFProgramController::onDocumentReadingFinished()
{
    QApplication::restoreOverrideCursor();

    AsyncReadingResult result = m_future.result();
    m_future = QFuture<AsyncReadingResult>();
    m_futureWatcher->deleteLater();
    m_futureWatcher = nullptr;

    switch (result.result)
    {
        case pdf::PDFDocumentReader::Result::OK:
        {
            // Mark current directory as this
            QFileInfo fileInfo(m_fileInfo.originalFileName);
            if (isRememberingDocuments())
            {
                m_settings->setDirectory(fileInfo.dir().absolutePath());
            }

            // We add file to recent files only, if we have successfully read the document
            if (isRememberingDocuments())
            {
                m_recentFileManager->addRecentFile(m_fileInfo.originalFileName);
            }

            m_pdfDocument = qMove(result.document);
            m_signatures = qMove(result.signatures);
            m_isSignatureLossConfirmed = false;
            pdf::PDFModifiedDocument document(m_pdfDocument.data(), m_optionalContentActivity);
            setDocument(document, m_signatures, true);

            if (m_formManager)
            {
                m_formManager->performPaging();
            }

            pdf::PDFDocumentRequirements requirements = pdf::PDFDocumentRequirements::parse(&m_pdfDocument->getStorage(), m_pdfDocument->getCatalog()->getRequirements());
            constexpr pdf::PDFDocumentRequirements::Requirements requirementFlags = pdf::PDFDocumentRequirements::Requirements(pdf::PDFDocumentRequirements::OCInteract |
                                                                                                                               pdf::PDFDocumentRequirements::OCAutoStates |
                                                                                                                               pdf::PDFDocumentRequirements::Navigation |
                                                                                                                               pdf::PDFDocumentRequirements::Attachment |
                                                                                                                               pdf::PDFDocumentRequirements::DigSigValidation |
                                                                                                                               pdf::PDFDocumentRequirements::Encryption);
            pdf::PDFDocumentRequirements::ValidationResult requirementResult = requirements.validate(requirementFlags);
            if (requirementResult.isError())
            {
                QMessageBox::critical(m_mainWindow, QApplication::applicationDisplayName(), requirementResult.message);
            }
            else if (requirementResult.isWarning())
            {
                QMessageBox::warning(m_mainWindow, QApplication::applicationDisplayName(), requirementResult.message);
            }

            if (m_formManager && m_formManager->hasUnlockedCalculatedFields())
            {
                QMessageBox::information(m_mainWindow, QApplication::applicationDisplayName(),
                                         tr("The form contains fields, whose values are calculated by scripts. Scripts are not executed, so these fields were unlocked and you have to fill in their values manually."));
            }

            QSettings settings(QSettings::IniFormat, QSettings::UserScope, QCoreApplication::organizationName(), QCoreApplication::applicationName());

            settings.beginGroup("LastOpenedDocumentPages");
            QVariant lastOpenedPage = settings.value(m_fileInfo.absoluteFilePath, QVariant());
            settings.endGroup();

            if (lastOpenedPage.isValid() && isRememberingDocuments() && isReopeningAtLastPage())
            {
                m_pdfWidget->getDrawWidgetProxy()->goToPage(lastOpenedPage.toInt());
            }

            m_mainWindowInterface->setStatusBarMessage(tr("Document '%1' was successfully loaded!").arg(m_fileInfo.fileName), 4000);
            break;
        }

        case pdf::PDFDocumentReader::Result::Failed:
        {
            QMessageBox::critical(m_mainWindow, QApplication::applicationDisplayName(), tr("Document read error: %1").arg(result.errorMessage));
            break;
        }

        case pdf::PDFDocumentReader::Result::Cancelled:
            break; // Do nothing, user cancelled the document reading
    }

    // PDF Fire: the new tab of a document, which was not opened, is removed - the
    // document shown before is shown again
    if (!m_pdfDocument && m_currentTab >= 0 && m_currentTab < int(m_tabs.size()) && m_tabs.size() > 1)
    {
        const int failedTab = m_currentTab;
        const int previousTab = m_previousTab;
        m_tabs.erase(m_tabs.begin() + failedTab);
        m_currentTab = -1;
        int tabToShow = previousTab >= 0 ? previousTab : 0;
        if (tabToShow > failedTab)
        {
            --tabToShow;
        }
        restoreDocumentTab(qBound(0, tabToShow, int(m_tabs.size()) - 1));
    }

    updateActionsAvailability();
    Q_EMIT documentTabsChanged();
}

void PDFProgramController::onDocumentModified(pdf::PDFModifiedDocument document)
{
    // We will create undo/redo step from old document, with flags from the new,
    // because new document is modification of old document with flags.

    pdf::PDFBoolGuard guard(m_isDocumentSetInProgress);

    if (m_undoRedoManager && m_pdfDocument)
    {
        m_undoRedoManager->createUndo(document, m_pdfDocument);
    }

    // Retain pointer on old document, because during the update,
    // old pointer must be valid, because some widgets holds raw
    // pointer.
    pdf::PDFDocumentPointer oldDocument = std::move(m_pdfDocument);
    Q_UNUSED(oldDocument);

    m_pdfDocument = document;
    document.setOptionalContentActivity(m_optionalContentActivity);
    setDocument(document, {}, false);
}

void PDFProgramController::onDocumentUndoRedo(pdf::PDFModifiedDocument document)
{
    m_pdfDocument = document;
    document.setOptionalContentActivity(m_optionalContentActivity);
    setDocument(document, {}, false);
}

void PDFProgramController::setDocument(pdf::PDFModifiedDocument document, std::vector<pdf::PDFSignatureVerificationResult> signatureVerificationResult, bool isCurrentSaved)
{
    if (document.hasReset())
    {
        if (m_optionalContentActivity)
        {
            // We use deleteLater, because we want to avoid consistency problem with model
            // (we set document to the model before activity).
            m_optionalContentActivity->deleteLater();
            m_optionalContentActivity = nullptr;
        }

        if (document)
        {
            m_optionalContentActivity = new pdf::PDFOptionalContentActivity(document, pdf::OCUsage::View, this);
        }

        if (m_undoRedoManager && !document.hasFlag(pdf::PDFModifiedDocument::PreserveUndoRedo))
        {
            m_undoRedoManager->clear();
        }
    }
    else if (m_optionalContentActivity)
    {
        Q_ASSERT(document);
        m_optionalContentActivity->setDocument(document);
    }

    document.setOptionalContentActivity(m_optionalContentActivity);

    if (m_annotationManager)
    {
        m_annotationManager->setDocument(document);
    }

    if (m_bookmarkManager)
    {
        m_bookmarkManager->setDocument(document);
    }

    if (m_formManager)
    {
        m_formManager->setDocument(document);
    }

    if (m_toolManager)
    {
        m_toolManager->setDocument(document);
    }

    if (m_textToSpeech)
    {
        m_textToSpeech->setDocument(document);
    }

    if (m_undoRedoManager)
    {
        m_undoRedoManager->setIsCurrentSaved(isCurrentSaved);
    }

    std::vector<pdf::PDFSignatureVerificationResult> fullscreenSignatureVerificationResult = signatureVerificationResult;
    m_pdfWidget->setDocument(document, std::move(signatureVerificationResult));
    if (m_fullscreenWidget)
    {
        m_fullscreenWidget->setDocument(document, std::move(fullscreenSignatureVerificationResult));
    }
    m_mainWindowInterface->setDocument(document);
    m_CMSManager->setDocument(document);

    updateTitle();
    m_mainWindowInterface->updateUI(true);

    for (const auto& plugin : m_loadedPlugins)
    {
        plugin.second->setDocument(document);
    }

    if (m_pdfDocument && document.hasReset() && !document.hasPreserveView())
    {
        const pdf::PDFCatalog* catalog = m_pdfDocument->getCatalog();

        QSettings settings(QSettings::IniFormat, QSettings::UserScope, QCoreApplication::organizationName(), QCoreApplication::applicationName());
        settings.beginGroup("PageLayoutPerDocumentSettings");
        // PDF Fire: a new document has no file, so it has no stored page layout
        const QString defaultPageLayout = pdf::PDFPageLayoutUtils::convertPageLayoutToString(catalog->getPageLayout());
        QString pageLayoutStored = (m_fileInfo.absoluteFilePath.isEmpty() || !isRememberingDocuments()) ? defaultPageLayout : settings.value(m_fileInfo.absoluteFilePath, defaultPageLayout).toString();
        settings.endGroup();

        pdf::PageLayout pageLayout = pdf::PDFPageLayoutUtils::convertStringToPageLayout(pageLayoutStored, catalog->getPageLayout());

        // PDF Fire: a document is scrolled continuously, page after page with a gap between
        // them, as in Acrobat, Word and LibreOffice. "Single page" (one page at a time - the
        // wheel jumped to the next page without warning) is the default of PDF for documents,
        // which do not ask for any layout, and it was remembered for every opened document;
        // it is used only when chosen in the View tab during the work.
        if (pageLayout == pdf::PageLayout::SinglePage)
        {
            pageLayout = pdf::PageLayout::OneColumn;
        }
        setPageLayout(pageLayout);
        updatePageLayoutActions();

        if (const pdf::PDFAction* action = catalog->getOpenAction())
        {
            onActionTriggered(action);
        }
    }

    updateActionsAvailability();
}

void PDFProgramController::reloadDocument(const QString& fileName)
{
    // PDF Fire: the file was just written by a plugin (a signed copy saved over the open
    // document) - it is read again, in its own tab, instead of showing the old content
    m_isReloadRequested = true;
    openDocument(fileName);
}

void PDFProgramController::closeDocument()
{
    if (m_isFullscreenMode)
    {
        leaveFullscreenMode();
    }

    if (m_pdfDocument && !m_fileInfo.absoluteFilePath.isEmpty())
    {
        std::vector<pdf::PDFInteger> pages = m_pdfWidget->getDrawWidget()->getCurrentPages();

        if (!pages.empty() && isRememberingDocuments() && isReopeningAtLastPage())
        {
            QSettings settings(QSettings::IniFormat, QSettings::UserScope, QCoreApplication::organizationName(), QCoreApplication::applicationName());

            settings.beginGroup("LastOpenedDocumentPages");
            settings.setValue(m_fileInfo.absoluteFilePath, int(pages.front()));
            settings.endGroup();
        }

        savePageLayoutPerDocument();
    }

    m_signatures.clear();
    setDocument(pdf::PDFModifiedDocument(), {}, true);
    m_pdfDocument.reset();
    updateActionsAvailability();
    updateTitle();
    updateFileInfo(QString());
}

void PDFProgramController::updateRenderingOptionActions()
{
    const pdf::PDFRenderer::Features features = m_settings->getFeatures();
    for (QAction* action : m_actionManager->getRenderingOptionActions())
    {
        action->setChecked(features.testFlag(static_cast<pdf::PDFRenderer::Feature>(action->data().toInt())));
    }
}

void PDFProgramController::updateBookmarkSettings()
{
    const bool enable = m_settings->getSettings().m_autoGenerateBookmarks;

    if (m_bookmarkManager)
    {
        m_bookmarkManager->setGenerateBookmarksAutomatically(enable);
    }

    QAction* action = m_actionManager->getAction(PDFActionManager::BookmarkGenerateAutomatically);
    if (action)
    {
        action->setChecked(enable);
    }
}

void PDFProgramController::updateTitle()
{
    if (m_pdfDocument)
    {
        QString title = m_pdfDocument->getInfo()->title;

        if (title.isEmpty())
        {
            title = m_fileInfo.fileName;
        }

        if (title.isEmpty())
        {
            // PDF Fire: a new document, which was not saved yet
            title = tr("Untitled");
        }

        if (m_undoRedoManager && !m_undoRedoManager->isCurrentSaved())
        {
            title += "*";
        }

        // PDF Fire: as "(SECURED)" of Acrobat - the author restricted, what may be done
        if (pdf::PDFFirePermissions::getProtectionSummary(m_pdfDocument.data()).isRestricted)
        {
            title += tr(" (Protected)");
        }

        m_mainWindow->setWindowTitle(tr("%1 - %2").arg(title, QApplication::applicationDisplayName()));
    }
    else
    {
        m_mainWindow->setWindowTitle(QApplication::applicationDisplayName());
    }

    // PDF Fire: the tab shows the name and the modification too
    Q_EMIT documentTabsChanged();
}

void PDFProgramController::updatePageLayoutActions()
{
    for (PDFActionManager::Action action : { PDFActionManager::PageLayoutSinglePage, PDFActionManager::PageLayoutContinuous,
                                             PDFActionManager::PageLayoutTwoPages, PDFActionManager::PageLayoutTwoColumns })
    {
        m_actionManager->setChecked(action, false);
    }

    const pdf::PageLayout pageLayout = m_pdfWidget->getDrawWidgetProxy()->getPageLayout();
    switch (pageLayout)
    {
        case pdf::PageLayout::SinglePage:
            m_actionManager->setChecked(PDFActionManager::PageLayoutSinglePage, true);
            break;

        case pdf::PageLayout::OneColumn:
            m_actionManager->setChecked(PDFActionManager::PageLayoutContinuous, true);
            break;

        case pdf::PageLayout::TwoColumnLeft:
        case pdf::PageLayout::TwoColumnRight:
            m_actionManager->setChecked(PDFActionManager::PageLayoutTwoColumns, true);
            m_actionManager->setChecked(PDFActionManager::PageLayoutFirstPageOnRightSide, pageLayout == pdf::PageLayout::TwoPagesRight);
            break;

        case pdf::PageLayout::TwoPagesLeft:
        case pdf::PageLayout::TwoPagesRight:
            m_actionManager->setChecked(PDFActionManager::PageLayoutTwoPages, true);
            m_actionManager->setChecked(PDFActionManager::PageLayoutFirstPageOnRightSide, pageLayout == pdf::PageLayout::TwoPagesRight);
            break;

        default:
            Q_ASSERT(false);
    }

    m_actionManager->setChecked(PDFActionManager::FullscreenMode, m_isFullscreenMode);
}

void PDFProgramController::enterFullscreenMode()
{
    if (m_isFullscreenMode || !m_pdfDocument)
    {
        return;
    }

    m_isFullscreenMode = true;

    m_fullscreenWidget = new PDFFullscreenWidget(m_CMSManager, m_settings->getRendererEngine(), m_mainWindow);
    connect(m_fullscreenWidget, &PDFFullscreenWidget::exitRequested, this, [this]()
    {
        if (QAction* action = m_actionManager->getAction(PDFActionManager::FullscreenMode))
        {
            action->setChecked(false);
        }
        leaveFullscreenMode();
    });

    pdf::PDFWidget* fullscreenPdfWidget = m_fullscreenWidget->getPdfWidget();
    fullscreenPdfWidget->updateCacheLimits(qsizetype(m_settings->getCompiledPageCacheLimit() * 1024LL),
                                           m_settings->getThumbnailsCacheLimit(),
                                           m_settings->getFontCacheLimit(),
                                           m_settings->getInstancedFontCacheLimit());
    fullscreenPdfWidget->setSmoothWheelScrolling(m_settings->getSettings().m_smoothWheelScrolling);
    fullscreenPdfWidget->setWheelScrollSpeed(m_settings->getSettings().m_wheelScrollHorizontalSpeedPercent, m_settings->getSettings().m_wheelScrollVerticalSpeedPercent);
    fullscreenPdfWidget->getDrawWidgetProxy()->setProgress(m_progress);
    fullscreenPdfWidget->getDrawWidgetProxy()->setFeatures(m_settings->getFeatures());
    fullscreenPdfWidget->getDrawWidgetProxy()->setPreferredMeshResolutionRatio(m_settings->getPreferredMeshResolutionRatio());
    fullscreenPdfWidget->getDrawWidgetProxy()->setMinimalMeshResolutionRatio(m_settings->getMinimalMeshResolutionRatio());
    fullscreenPdfWidget->getDrawWidgetProxy()->setColorTolerance(m_settings->getColorTolerance());
    fullscreenPdfWidget->setDocument(pdf::PDFModifiedDocument(m_pdfDocument, m_optionalContentActivity), m_signatures);

    const std::vector<pdf::PDFInteger> currentPages = m_pdfWidget->getDrawWidget()->getCurrentPages();
    if (!currentPages.empty())
    {
        fullscreenPdfWidget->getDrawWidgetProxy()->goToPage(currentPages.front());
    }
    fullscreenPdfWidget->getDrawWidgetProxy()->zoom(m_pdfWidget->getDrawWidgetProxy()->getZoom());

    fullscreenPdfWidget->getDrawWidgetProxy()->setPageLayout(pdf::PageLayout::SinglePage);

    m_fullscreenWidget->showFullScreen();
    fullscreenPdfWidget->setFocus();
    updatePageLayoutActions();
    updateActionsAvailability();
}

void PDFProgramController::leaveFullscreenMode()
{
    if (!m_isFullscreenMode)
    {
        return;
    }

    m_isFullscreenMode = false;

    pdf::PDFInteger targetPage = -1;
    pdf::PDFReal targetZoom = m_pdfWidget->getDrawWidgetProxy()->getZoom();
    if (m_fullscreenWidget)
    {
        if (pdf::PDFWidget* fullscreenPdfWidget = m_fullscreenWidget->getPdfWidget())
        {
            const std::vector<pdf::PDFInteger> currentPages = fullscreenPdfWidget->getDrawWidget()->getCurrentPages();
            if (!currentPages.empty())
            {
                targetPage = currentPages.front();
            }
            targetZoom = fullscreenPdfWidget->getDrawWidgetProxy()->getZoom();
        }

        m_fullscreenWidget->deleteLater();
        m_fullscreenWidget = nullptr;
    }

    if (targetPage >= 0)
    {
        m_pdfWidget->getDrawWidgetProxy()->goToPage(targetPage);
    }
    m_pdfWidget->getDrawWidgetProxy()->zoom(targetZoom);
    updatePageLayoutActions();
    updateActionsAvailability();
    m_pdfWidget->setFocus();
}

void PDFProgramController::loadPlugins()
{
    QStringList availablePlugins;
    QDir directory(QApplication::applicationDirPath() + "/" PDF4QT_PLUGINS_RELATIVE_PATH);
#if defined(Q_OS_WIN)
    availablePlugins = directory.entryList(QStringList("*.dll"));
#elif defined(Q_OS_UNIX)
    availablePlugins = directory.entryList(QStringList("*.so"));
#else
    static_assert(false, "Implement this for another OS!");
#endif

    // PDF Fire: a plugin added by a newer version (like the form maker) is enabled,
    // even when the user has a saved list of the enabled plugins - otherwise the new
    // feature would be silently missing (PDF4QT users report plugins they cannot
    // find). The plugins, which the application has already seen, are remembered;
    // only the plugins never seen before are enabled this way, so a plugin disabled
    // by the user stays disabled.
    QSettings pluginSettings(QSettings::IniFormat, QSettings::UserScope, QCoreApplication::organizationName(), QCoreApplication::applicationName());
    pluginSettings.beginGroup("Plugins");
    const QStringList upstreamPlugins = { "AudioBook", "Dimensions", "Editor", "ObjectInspector", "OutputPreview", "Redact", "Scanner", "Signature", "SoftProofing" };
    const QStringList knownPlugins = pluginSettings.value("KnownPlugins", upstreamPlugins).toStringList();
    QStringList seenPlugins;
    bool isEnabledPluginAdded = false;

    for (const QString& availablePlugin : availablePlugins)
    {
        QString pluginFileName = directory.absoluteFilePath(availablePlugin);
        QPluginLoader loader(pluginFileName);
        if (loader.load())
        {
            QJsonObject metaData = loader.metaData();
            m_plugins.emplace_back(pdf::PDFPluginInfo::loadFromJson(&metaData));
            m_plugins.back().pluginFile = availablePlugin;
            m_plugins.back().pluginFileWithPath = pluginFileName;

            QString pluginName = m_plugins.back().name;
            seenPlugins << pluginName;
            if (!m_loadAllPlugins && !knownPlugins.contains(pluginName) && !m_enabledPlugins.contains(pluginName))
            {
                m_enabledPlugins << pluginName;
                isEnabledPluginAdded = true;
            }
            if (!m_enabledPlugins.contains(pluginName) && !m_loadAllPlugins)
            {
                loader.unload();
                continue;
            }

            if (m_loadAllPlugins)
            {
                m_enabledPlugins << pluginName;
            }

            pdf::PDFPlugin* plugin = qobject_cast<pdf::PDFPlugin*>(loader.instance());
            if (plugin)
            {
                m_loadedPlugins.push_back(std::make_pair(m_plugins.back(), plugin));
            }
        }
    }
    m_loadAllPlugins = false;

    QStringList allKnownPlugins = knownPlugins;
    for (const QString& pluginName : seenPlugins)
    {
        if (!allKnownPlugins.contains(pluginName))
        {
            allKnownPlugins << pluginName;
        }
    }
    pluginSettings.setValue("KnownPlugins", allKnownPlugins);
    if (isEnabledPluginAdded && pluginSettings.contains("EnabledPlugins"))
    {
        pluginSettings.setValue("EnabledPlugins", m_enabledPlugins);
    }
    pluginSettings.endGroup();

    auto comparator = [](const std::pair<pdf::PDFPluginInfo, pdf::PDFPlugin*>& l, const std::pair<pdf::PDFPluginInfo, pdf::PDFPlugin*>& r)
    {
        return l.first.name < r.first.name;
    };
    std::sort(m_loadedPlugins.begin(), m_loadedPlugins.end(), comparator);

    bool isPluginToolBarBreakNeeded = true;

    for (const auto& plugin : m_loadedPlugins)
    {
        plugin.second->setDataExchangeInterface(this);
        plugin.second->setWidget(m_pdfWidget);
        plugin.second->setCMSManager(m_CMSManager);
        std::vector<QAction*> actions = plugin.second->getActions();
        std::vector<QAction*> toolbarActions = plugin.second->getToolbarActions();

        if (!actions.empty())
        {
            QToolBar* toolBar = nullptr;

            // A plugin with many actions can keep its toolbar small, or have no
            // toolbar at all, and offer all the actions in its menu only.
            if (!toolbarActions.empty())
            {
                if (isPluginToolBarBreakNeeded)
                {
                    // Toolbars of the plugins are placed in their own row, so they do not
                    // push the toolbar of the application out of the window. Qt does not
                    // wrap the toolbars by itself, a new row is created only by a toolbar
                    // break. The user can rearrange the toolbars, the arrangement is then
                    // restored from the window state.
                    m_mainWindow->addToolBarBreak();
                    isPluginToolBarBreakNeeded = false;
                }

                toolBar = m_mainWindow->addToolBar(plugin.first.name);
                toolBar->setObjectName(QString("Plugin_Toolbar_%1").arg(plugin.first.name));
                m_mainWindowInterface->adjustToolbar(toolBar);
            }

            QMenu* menu = m_mainWindowInterface->addToolMenu(plugin.second->getPluginMenuName(), plugin.second->getPluginMenuLocation());
            for (QAction* action : actions)
            {
                if (!action)
                {
                    menu->addSeparator();
                    continue;
                }

                m_actionManager->addAdditionalAction(action);
                menu->addAction(action);
            }

            for (QAction* action : toolbarActions)
            {
                if (!action)
                {
                    toolBar->addSeparator();
                    continue;
                }

                toolBar->addAction(action);
            }
        }
    }
}

void PDFProgramController::writeSettings()
{
    Q_ASSERT(!m_isFactorySettingsBeingRestored);

    QSettings settings(QSettings::IniFormat, QSettings::UserScope, QCoreApplication::organizationName(), QCoreApplication::applicationName());
    settings.setValue("geometry", m_mainWindow->saveGeometry());
    settings.setValue("windowState", m_mainWindow->saveState());

    m_settings->writeSettings(settings);

    // Save action shortcuts
    settings.beginGroup("Actions");
    for (QAction* action : m_actionManager->getActions())
    {
        QString name = action->objectName();
        if (!name.isEmpty())
        {
            QString accelerator = action->shortcut().toString(QKeySequence::PortableText);
            settings.setValue(name, accelerator);
        }
    }
    settings.endGroup();

    // Save recent files
    settings.beginGroup("RecentFiles");
    settings.setValue("MaximumRecentFilesCount", m_recentFileManager->getRecentFilesLimit());
    settings.setValue("RecentFileList", isRememberingDocuments() ? m_recentFileManager->getRecentFiles() : QStringList());
    settings.endGroup();

    // Save allowed plugins
    settings.beginGroup("Plugins");
    settings.setValue("EnabledPlugins", m_enabledPlugins);
    settings.endGroup();

    // Save trusted certificates
    m_certificateStore.saveDefaultUserCertificates();
}

void PDFProgramController::resetSettings()
{
    if (!canClose())
    {
        return;
    }

    if (QMessageBox::question(m_mainWindow, tr("Reset Settings"), tr("Do you wish to restore the default factory settings of the program? All settings changed by the user will be deleted. Application will be closed."), QMessageBox::Yes, QMessageBox::No) == QMessageBox::Yes)
    {
        closeDocument();

        QSettings settings(QSettings::IniFormat, QSettings::UserScope, QCoreApplication::organizationName(), QCoreApplication::applicationName());
        settings.clear();

        QMessageBox::information(m_mainWindow, tr("Reset Settings"), tr("Default factory settings were restored. Application will be now closed."));
        m_isFactorySettingsBeingRestored = true;
        m_mainWindow->close();
    }
}

void PDFProgramController::clearRecentFileHistory()
{
    m_recentFileManager->clearRecentFiles();
}

bool PDFProgramController::isRememberingDocuments()
{
    QSettings settings(QSettings::IniFormat, QSettings::UserScope, QCoreApplication::organizationName(), QCoreApplication::applicationName());
    return settings.value("PDFFire/rememberDocuments", true).toBool();
}

bool PDFProgramController::isReopeningAtLastPage()
{
    QSettings settings(QSettings::IniFormat, QSettings::UserScope, QCoreApplication::organizationName(), QCoreApplication::applicationName());
    return settings.value("PDFFire/reopenAtLastPage", true).toBool();
}

void PDFProgramController::setDocumentMemorySettings(bool rememberDocuments, bool reopenAtLastPage)
{
    QSettings settings(QSettings::IniFormat, QSettings::UserScope, QCoreApplication::organizationName(), QCoreApplication::applicationName());
    settings.setValue("PDFFire/rememberDocuments", rememberDocuments);
    settings.setValue("PDFFire/reopenAtLastPage", reopenAtLastPage);

    // Switching the memory off also forgets what has been remembered so far
    if (!rememberDocuments || !reopenAtLastPage)
    {
        settings.remove("LastOpenedDocumentPages");
    }
    if (!rememberDocuments)
    {
        settings.remove("PageLayoutPerDocumentSettings");
        settings.setValue("RecentFiles/RecentFileList", QStringList());

        if (m_recentFileManager)
        {
            m_recentFileManager->clearRecentFiles();
        }

        // The folder of the last opened document is forgotten too
        const QString documentsDirectory = QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation);
        m_settings->setDirectory(documentsDirectory);
        settings.setValue("ViewerSettings/defaultDirectory", documentsDirectory);
    }
}

void PDFProgramController::onActionOptionsTriggered()
{
    PDFViewerSettingsDialog::OtherSettings otherSettings;
    otherSettings.maximumRecentFileCount = m_recentFileManager->getRecentFilesLimit();
    otherSettings.rememberDocuments = isRememberingDocuments();
    otherSettings.reopenAtLastPage = isReopeningAtLastPage();

    PDFViewerSettingsDialog dialog(m_settings->getSettings(), m_settings->getColorManagementSystemSettings(),
                                   otherSettings, m_certificateStore, m_actionManager->getActions(), m_CMSManager,
                                   m_enabledPlugins, m_plugins, m_mainWindow);
    if (dialog.exec() == QDialog::Accepted)
    {
        const bool pluginsChanged = m_enabledPlugins != dialog.getEnabledPlugins();

        m_settings->setSettings(dialog.getSettings());
        m_settings->setColorManagementSystemSettings(dialog.getCMSSettings());
        m_CMSManager->setSettings(m_settings->getColorManagementSystemSettings());
        if (m_recentFileManager)
        {
            m_recentFileManager->setRecentFilesLimit(dialog.getOtherSettings().maximumRecentFileCount);
        }
        setDocumentMemorySettings(dialog.getOtherSettings().rememberDocuments, dialog.getOtherSettings().reopenAtLastPage);
        if (m_textToSpeech)
        {
            m_textToSpeech->setSettings(m_settings);
        }
        if (m_formManager)
        {
            m_formManager->setAppearanceFlags(m_settings->getSettings().m_formAppearanceFlags);
        }
        m_certificateStore = dialog.getCertificateStore();
        m_enabledPlugins = dialog.getEnabledPlugins();
        updateMagnifierToolSettings();
        updateUndoRedoSettings();

        if (pluginsChanged)
        {
            QMessageBox::information(m_mainWindow, tr("Plugins"), tr("Plugin on/off state has been changed. Please restart application to apply settings."));
        }
    }
}

void PDFProgramController::onActionCertificateManagerTriggered()
{
    pdf::PDFCertificateManagerDialog dialog(getMainWindow());
    dialog.exec();
}

void PDFProgramController::onDrawSpaceChanged()
{
    if (!m_isDocumentSetInProgress)
    {
        m_mainWindowInterface->updateUI(false);
    }
}

void PDFProgramController::onPageLayoutChanged()
{
    m_mainWindowInterface->updateUI(false);
    updatePageLayoutActions();
}

void PDFProgramController::onActionOpenTriggered()
{
    // PDF Fire: pictures (scanned TIFF files) are opened as new PDF documents
    const QString pdfPatterns = QStringLiteral("*.pdf *.pdF *.pDf *.pDF *.Pdf *.PdF *.PDf *.PDF");
    const QString imagePatterns = QStringLiteral("*.tif *.tiff *.TIF *.TIFF *.png *.jpg *.jpeg *.jpe *.bmp *.gif *.webp *.PNG *.JPG *.JPEG");
    const QString filter = tr("PDF documents and pictures (%1 %2);;PDF document (%1);;Pictures - opened as a new PDF (%2);;All files (*)").arg(pdfPatterns, imagePatterns);
    QString fileName = QFileDialog::getOpenFileName(m_mainWindow, tr("Select PDF document"), m_settings->getDirectory(), filter);
    if (!fileName.isEmpty())
    {
        openDocument(fileName);
    }
}

void PDFProgramController::onActionCloseTriggered()
{
    // PDF Fire: Close closes the tab of the shown document
    if (m_currentTab >= 0)
    {
        closeDocumentTab(m_currentTab);
        return;
    }

    if (askForSaveDocumentBeforeClose())
    {
        closeDocument();
    }
}

std::vector<PDFProgramController::DocumentTabInfo> PDFProgramController::getDocumentTabs() const
{
    std::vector<DocumentTabInfo> result;
    for (int i = 0; i < int(m_tabs.size()); ++i)
    {
        const bool isCurrent = (i == m_currentTab);
        const PDFFileInfo& fileInfo = isCurrent ? m_fileInfo : m_tabs[i].fileInfo;

        DocumentTabInfo info;
        info.title = fileInfo.fileName.isEmpty() ? tr("Untitled") : fileInfo.fileName;
        info.toolTip = fileInfo.absoluteFilePath.isEmpty() ? info.title : fileInfo.absoluteFilePath;
        info.isModified = isCurrent ? (m_undoRedoManager && !m_undoRedoManager->isCurrentSaved()) : !m_tabs[i].undoRedoState.isCurrentSaved;
        result.push_back(info);
    }
    return result;
}

void PDFProgramController::storeCurrentDocumentTab()
{
    if (m_currentTab < 0 || m_currentTab >= int(m_tabs.size()))
    {
        return;
    }

    // Changes held by a plugin (an edited page content) are written to the document,
    // so they stay with it
    for (const auto& plugin : m_loadedPlugins)
    {
        if (plugin.second->hasUnwrittenChanges())
        {
            plugin.second->writeUnwrittenChanges();
        }
    }

    DocumentTab& tab = m_tabs[m_currentTab];
    tab.document = m_pdfDocument;
    tab.fileInfo = m_fileInfo;
    tab.signatures = m_signatures;
    tab.isSignatureLossConfirmed = m_isSignatureLossConfirmed;
    tab.undoRedoState = m_undoRedoManager ? m_undoRedoManager->takeState() : PDFUndoRedoManager::State();

    const std::vector<pdf::PDFInteger> pages = m_pdfWidget->getDrawWidget()->getCurrentPages();
    tab.pageIndex = pages.empty() ? 0 : pages.front();
    tab.zoom = m_pdfWidget->getDrawWidgetProxy()->getZoom();
}

void PDFProgramController::restoreDocumentTab(int index)
{
    if (index < 0 || index >= int(m_tabs.size()))
    {
        return;
    }

    DocumentTab tab = m_tabs[index];
    m_tabs[index].undoRedoState = PDFUndoRedoManager::State();
    m_previousTab = m_currentTab;
    m_currentTab = index;

    updateFileInfo(tab.fileInfo.originalFileName);
    m_fileInfo = tab.fileInfo;
    updateFileWatcher(false);
    m_signatures = tab.signatures;
    m_isSignatureLossConfirmed = tab.isSignatureLossConfirmed;
    m_pdfDocument = tab.document;

    if (m_pdfDocument)
    {
        pdf::PDFModifiedDocument document(m_pdfDocument, m_optionalContentActivity, pdf::PDFModifiedDocument::ModificationFlags(pdf::PDFModifiedDocument::Reset | pdf::PDFModifiedDocument::PreserveView));
        setDocument(document, m_signatures, tab.undoRedoState.isCurrentSaved);
    }

    if (m_undoRedoManager)
    {
        m_undoRedoManager->restoreState(std::move(tab.undoRedoState));
    }

    if (m_pdfDocument)
    {
        if (tab.zoom > 0.0)
        {
            m_pdfWidget->getDrawWidgetProxy()->zoom(tab.zoom);
        }
        m_pdfWidget->getDrawWidgetProxy()->goToPage(tab.pageIndex);
    }

    updateTitle();
    updateActionsAvailability();
    Q_EMIT documentTabsChanged();
}

void PDFProgramController::prepareNewDocumentTab()
{
    if (m_pdfDocument)
    {
        storeCurrentDocumentTab();
        m_tabs.emplace_back();
        m_previousTab = m_currentTab;
        m_currentTab = int(m_tabs.size()) - 1;

        // The shown document is kept in its tab; the program is cleared for the new one
        // (the history was taken by the tab)
        closeDocument();
    }
    else if (m_tabs.empty())
    {
        m_tabs.emplace_back();
        m_previousTab = -1;
        m_currentTab = 0;
    }

    Q_EMIT documentTabsChanged();
}

void PDFProgramController::switchToDocumentTab(int index)
{
    if (index == m_currentTab || index < 0 || index >= int(m_tabs.size()) || !canClose())
    {
        return;
    }

    storeCurrentDocumentTab();
    restoreDocumentTab(index);
}

bool PDFProgramController::closeDocumentTab(int index)
{
    if (index < 0 || index >= int(m_tabs.size()))
    {
        return true;
    }

    if (index != m_currentTab)
    {
        switchToDocumentTab(index);
    }

    if (!canClose() || !askForWriteUnwrittenChanges() || !askForSaveDocumentBeforeClose())
    {
        Q_EMIT documentTabsChanged();
        return false;
    }

    const int closedTab = m_currentTab;
    const int previousTab = m_previousTab;
    closeDocument();
    m_tabs.erase(m_tabs.begin() + closedTab);
    m_currentTab = -1;

    if (!m_tabs.empty())
    {
        // The tab shown before, otherwise the neighbour
        int tabToShow = (previousTab >= 0 && previousTab != closedTab) ? previousTab : closedTab;
        if (tabToShow > closedTab)
        {
            --tabToShow;
        }
        restoreDocumentTab(qBound(0, tabToShow, int(m_tabs.size()) - 1));
    }

    Q_EMIT documentTabsChanged();
    return true;
}

void PDFProgramController::moveDocumentTab(int from, int to)
{
    const int count = int(m_tabs.size());
    if (from == to || from < 0 || to < 0 || from >= count || to >= count)
    {
        return;
    }

    // The tabs keep their documents, only the order changes - the indices
    // of the shown and of the previous tab move with them
    auto moveIndex = [from, to](int index)
    {
        if (index == from)
        {
            return to;
        }
        if (from < to && index > from && index <= to)
        {
            return index - 1;
        }
        if (to < from && index >= to && index < from)
        {
            return index + 1;
        }
        return index;
    };

    DocumentTab tab = std::move(m_tabs[from]);
    m_tabs.erase(m_tabs.begin() + from);
    m_tabs.insert(m_tabs.begin() + to, std::move(tab));
    m_currentTab = moveIndex(m_currentTab);
    m_previousTab = m_previousTab >= 0 ? moveIndex(m_previousTab) : m_previousTab;

    // The tab bar has moved its tab already (the signal is not emitted, the tab
    // bar would be updated in the middle of the drag)
}

bool PDFProgramController::askForSaveAllDocumentsBeforeClose()
{
    // Every modified document is shown and the user is asked about it
    const int tabCount = int(m_tabs.size());
    for (int i = 0; i < tabCount; ++i)
    {
        const bool isModified = (i == m_currentTab) ? (m_undoRedoManager && !m_undoRedoManager->isCurrentSaved()) : !m_tabs[i].undoRedoState.isCurrentSaved;
        if (!isModified)
        {
            continue;
        }

        switchToDocumentTab(i);
        if (!askForSaveDocumentBeforeClose())
        {
            return false;
        }
    }

    return askForSaveDocumentBeforeClose();
}

void PDFProgramController::onActionGetSource()
{
    QDesktopServices::openUrl(QUrl("https://github.com/JakubMelka/PDF4QT"));
}

void PDFProgramController::onActionBecomeSponsor()
{
    QDesktopServices::openUrl(QUrl("https://github.com/sponsors/JakubMelka"));
}

void PDFProgramController::onActionAutomaticDocumentRefresh()
{
    updateFileWatcher();
}

void PDFProgramController::onActionBookmarkPage()
{
    std::vector<pdf::PDFInteger> currentPages = m_pdfWidget->getDrawWidget()->getCurrentPages();
    if (!currentPages.empty())
    {
        m_bookmarkManager->toggleBookmark(currentPages.front());
    }
}

void PDFProgramController::onActionBookmarkGoToNext()
{
    m_bookmarkManager->goToNextBookmark();
}

void PDFProgramController::onActionBookmarkGoToPrevious()
{
    m_bookmarkManager->goToPreviousBookmark();
}

void PDFProgramController::onActionBookmarkExport()
{
    if (!m_pdfDocument)
    {
        return;
    }

    QFileInfo fileInfo(m_fileInfo.originalFileName);
    QString saveFileName = QFileDialog::getSaveFileName(m_mainWindow, tr("Export Bookmarks As"), fileInfo.dir().absoluteFilePath(m_fileInfo.originalFileName).replace(".pdf", ".json"), tr("JSON (*.json);;All files (*.*)"));
    if (!saveFileName.isEmpty())
    {
        m_bookmarkManager->saveToFile(saveFileName);
    }
}

void PDFProgramController::onActionBookmarkImport()
{
    if (!m_pdfDocument)
    {
        return;
    }

    QFileInfo fileInfo(m_fileInfo.originalFileName);
    QString fileName = QFileDialog::getOpenFileName(m_mainWindow, tr("Select PDF document"), fileInfo.dir().absolutePath(), tr("JSON (*.json)"));
    if (!fileName.isEmpty())
    {
        m_bookmarkManager->loadFromFile(fileName);
    }
}

void PDFProgramController::onActionBookmarkGenerateAutomatically(bool checked)
{
    auto settings = m_settings->getSettings();
    settings.m_autoGenerateBookmarks = checked;
    m_settings->setSettings(settings);
    m_bookmarkManager->setGenerateBookmarksAutomatically(checked);
}

void PDFProgramController::onPageRenderingErrorsChanged(pdf::PDFInteger pageIndex, int errorsCount)
{
    if (errorsCount > 0)
    {
        m_mainWindowInterface->setStatusBarMessage(tr("Rendering of page %1: %2 errors occured.").arg(pageIndex + 1).arg(errorsCount), 4000);
    }
}

}   // namespace pdfviewer
