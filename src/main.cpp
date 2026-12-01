#include <QDebug>
#include <QKeyEvent>
#include <QProcess>
#include <QTimer>

// Qt Widgets https://doc.qt.io/qt-6/qtwidgets-index.html
#include <QActionGroup>
#include <QApplication>
// ---
#include <QDir>
#include <QFutureWatcher>
#include <QHBoxLayout>
#include <QLabel>
#include <QLockFile>
#include <QMenu>
#include <QMessageBox>
#include <QPainter>
#include <QPushButton>
#include <QSettings>
#include <QStyleOption>
#include <QWidget>
#include <QtConcurrent/QtConcurrent>

#include "core/constants.h"
#include "core/ddcutil-wrapper.h"
#include <KAboutData>
#include <KStatusNotifierItem>

class CustomWidget : public QWidget {
  Q_OBJECT

public:
  explicit CustomWidget(QWidget *parent = nullptr) : QWidget(parent) {
    // setWindowFlags(Qt::Window | Qt::FramelessWindowHint);

    // Ensure the widget can receive focus
    // setFocusPolicy(Qt::StrongFocus);

    // Install event filter to monitor global focus changes
    qApp->installEventFilter(this);
  }

  ~CustomWidget() { qApp->removeEventFilter(this); }

protected:
  // Required to add styling to the widget
  // https://doc.qt.io/qt-5/stylesheet-reference.html
  void paintEvent(QPaintEvent *) {
    QStyleOption opt;
    opt.initFrom(this);
    QPainter p(this);
    style()->drawPrimitive(QStyle::PE_Widget, &opt, &p, this);
  }

  // Close on Esc key (mimicking QMenu behavior)
  void keyPressEvent(QKeyEvent *event) override {
    if (event->key() == Qt::Key_Escape) {
      close();
      event->accept();
    } else {
      QWidget::keyPressEvent(event);
    }
  }

  // Close when focus is lost due to clicking outside the application
  bool eventFilter(QObject *obj, QEvent *event) override {
    if (event->type() == QEvent::FocusOut) {
      QFocusEvent *focusEvent = static_cast<QFocusEvent *>(event);
      if (focusEvent->reason() == Qt::ActiveWindowFocusReason) {
        close();
      }
    }
    return QWidget::eventFilter(obj, event);
  }
};

// Click and hold button to drag a window
class windowDragButton : public QPushButton {
public:
  windowDragButton(QWidget *parent, QWidget *targetWindow)
      : QPushButton(parent), m_targetWindow(targetWindow) {
    setFixedSize(22, 22);
    setText("≡");
    setToolTip("Drag to move");
    setFlat(true);
    setCursor(Qt::OpenHandCursor);
  }

protected:
  void mousePressEvent(QMouseEvent *event) override {
    if (event->button() == Qt::LeftButton) {
      m_lastGlobal = event->globalPosition().toPoint();
      setCursor(Qt::ClosedHandCursor);
      event->accept();
    }
    QPushButton::mousePressEvent(event);
  }

  void mouseMoveEvent(QMouseEvent *event) override {
    if (event->buttons() & Qt::LeftButton) {
      QPoint delta = event->globalPosition().toPoint() - m_lastGlobal;
      if (m_targetWindow)
        m_targetWindow->move(m_targetWindow->pos() + delta);
      m_lastGlobal = event->globalPosition().toPoint();
    }
    QPushButton::mouseMoveEvent(event);
  }

  void mouseReleaseEvent(QMouseEvent *event) override {
    setCursor(Qt::OpenHandCursor);
    QPushButton::mouseReleaseEvent(event);
  }

private:
  QWidget *m_targetWindow{nullptr};
  QPoint m_lastGlobal;
};

const QString CURRENT_BRIGHTNESS_TEXT = "Brightness: ";
const QString CURRENT_CONTRAST_TEXT = "Contrast: ";

/**
 * Handles enabling/disabling of increase/decrease buttons based on current value and range
 */
void handleButtonStates(short currentValue, std::pair<short, short> range, auto *increaseBtn,
                        auto *decreaseBtn) {
  if (currentValue == range.first) {
    increaseBtn->setEnabled(true);
    decreaseBtn->setEnabled(false);
  } else if (currentValue == range.second) {
    increaseBtn->setEnabled(false);
    decreaseBtn->setEnabled(true);
  } else {
    increaseBtn->setEnabled(true);
    decreaseBtn->setEnabled(true);
  }
}

void adjustProperty(QString vcpCode, short delta, short &currentValue,
                    std::pair<short, short> range, auto *increaseBtn, auto *decreaseBtn,
                    auto *currentValueLabel, QString PROPERTY_LABEL) {

  increaseBtn->setEnabled(false);
  decreaseBtn->setEnabled(false);

  short newValue = currentValue + delta;

  auto [minValue, maxValue] = range;
  if (newValue > maxValue)
    newValue = maxValue;
  else if (newValue < minValue)
    newValue = minValue;

  setVCPValueAsync(vcpCode, newValue,
                   [increaseBtn, decreaseBtn, currentValueLabel, PROPERTY_LABEL, range,
                    &currentValue, newValue](int exitCode) mutable {
                     if (exitCode != 0) {
                       qDebug() << "Failed to change property:" << exitCode;
                     } else {
                       qDebug() << "Property changed successfully!";
                       currentValue = newValue;
                     }

                     QTimer::singleShot(0, [increaseBtn, decreaseBtn, currentValueLabel,
                                            PROPERTY_LABEL, range, &currentValue]() {
                       handleButtonStates(currentValue, range, increaseBtn, decreaseBtn);

                       currentValueLabel->setText(PROPERTY_LABEL + QString::number(currentValue));
                     });
                   });
}

QMenu *createContextMenu(const short &currentBrightness, const short &currentContrast,
                         QApplication &app) {
  QMenu *contextMenu = new QMenu();

  QAction *brightnessAction =
      contextMenu->addAction(CURRENT_BRIGHTNESS_TEXT + QString::number(currentBrightness));
  brightnessAction->setEnabled(false);

  // QAction *increaseBrightnessAction =
  //     contextMenu->addAction("+" + QString::number(Constants::Display::Brightness::STEP));
  // QAction *decreaseBrightnessAction =
  //     contextMenu->addAction("-" + QString::number(Constants::Display::Brightness::STEP));

  // QObject::connect(
  //     increaseBrightnessAction, &QAction::triggered,
  //     [increaseBrightnessAction, decreaseBrightnessAction, brightnessAction,
  //     &currentBrightness]() {
  //       adjustProperty(
  //           QString::number(Constants::MCCS::VCPCode::std::BRIGHTNESS, 16),
  //           Constants::Display::Brightness::STEP, currentBrightness,
  //           {Constants::Display::CONTINUOUS_FEATURE_MIN, Constants::Display::Brightness::MAX},
  //           increaseBrightnessAction, decreaseBrightnessAction, brightnessAction,
  //           CURRENT_BRIGHTNESS_TEXT);
  //     });
  // QObject::connect(
  //     decreaseBrightnessAction, &QAction::triggered,
  //     [increaseBrightnessAction, decreaseBrightnessAction, brightnessAction,
  //     &currentBrightness]() {
  //       adjustProperty(
  //           QString::number(Constants::MCCS::VCPCode::std::BRIGHTNESS, 16),
  //           -Constants::Display::Brightness::STEP, currentBrightness,
  //           {Constants::Display::CONTINUOUS_FEATURE_MIN, Constants::Display::Brightness::MAX},
  //           increaseBrightnessAction, decreaseBrightnessAction, brightnessAction,
  //           CURRENT_BRIGHTNESS_TEXT);
  //     });

  QAction *contrastAction =
      contextMenu->addAction(CURRENT_CONTRAST_TEXT + QString::number(currentContrast));
  contrastAction->setEnabled(false);

  QAction *quitAction = contextMenu->addAction("Quit");
  QObject::connect(quitAction, &QAction::triggered, &app, &QApplication::quit);

  // Update the current brightness and contrast when the context menu is shown
  QObject::connect(
      contextMenu, &QMenu::aboutToShow,
      [brightnessAction, contrastAction, &currentBrightness, &currentContrast]() {
        brightnessAction->setText(CURRENT_BRIGHTNESS_TEXT + QString::number(currentBrightness));
        contrastAction->setText(CURRENT_CONTRAST_TEXT + QString::number(currentContrast));
      });

  return contextMenu;
}

auto createContinuousPropertyWidget(const QString &labelText, short &currentValue, short step,
                                    std::pair<short, short> range, QString vcpCode) {
  QWidget *propertyWidget = new QWidget();

  QHBoxLayout *propertyLayout = new QHBoxLayout(propertyWidget);
  propertyWidget->setLayout(propertyLayout);

  QLabel *propertyLabel = new QLabel(labelText + QString::number(currentValue));
  QPushButton *increaseButton = new QPushButton("+" + QString::number(step));
  QPushButton *decreaseButton = new QPushButton("-" + QString::number(step));
  propertyLayout->addWidget(decreaseButton);
  propertyLayout->addSpacing(10);

  propertyLayout->addWidget(propertyLabel);
  propertyLabel->setFixedWidth(120);
  propertyLabel->setAlignment(Qt::AlignCenter);

  propertyLayout->addSpacing(10);
  propertyLayout->addWidget(increaseButton);

  if (currentValue == range.first)
    decreaseButton->setEnabled(false);
  else if (currentValue == range.second)
    increaseButton->setEnabled(false);

  QObject::connect(increaseButton, &QPushButton::clicked,
                   [increaseButton, decreaseButton, propertyLabel, &currentValue, step, range,
                    vcpCode, labelText]() {
                     adjustProperty(vcpCode, step, currentValue, range, increaseButton,
                                    decreaseButton, propertyLabel, labelText);
                   });
  QObject::connect(decreaseButton, &QPushButton::clicked,
                   [increaseButton, decreaseButton, propertyLabel, &currentValue, step, range,
                    vcpCode, labelText]() {
                     adjustProperty(vcpCode, -step, currentValue, range, increaseButton,
                                    decreaseButton, propertyLabel, labelText);
                   });

  // Refresh the current value periodically
  QTimer *timer = new QTimer();
  QObject::connect(
      timer, &QTimer::timeout,
      [propertyLabel, labelText, &currentValue, vcpCode, range, increaseButton, decreaseButton]() {
        // Skip the refresh to avoid races/overwrites.
        if (!increaseButton->isEnabled() && !decreaseButton->isEnabled()) {
          qDebug() << "Property change in progress. Skipping refresh.";
          return;
        }

        // Prevent waking up the monitor if it's off
        const QString path_base = "/sys/class/drm/card1-HDMI-A-1";
        const QString path_status = path_base + "/status";
        const QString path_enabled = path_base + "/enabled";

        QFile f_status(path_status);
        QFile f_enabled(path_enabled);
        if (!f_enabled.exists() || !f_status.exists()) {
          qDebug() << "Monitor connector not present:" << path_base;
          return;
        }
        if (!f_enabled.open(QIODevice::ReadOnly | QIODevice::Text)) {
          qDebug() << "Failed to open" << path_enabled;
          return;
        }
        if (!f_status.open(QIODevice::ReadOnly | QIODevice::Text)) {
          qDebug() << "Failed to open" << path_status;
          return;
        }
        QByteArray st_enabled = f_enabled.readAll().trimmed();
        QByteArray st_status = f_status.readAll().trimmed();
        if (st_status != "connected" || st_enabled != "enabled") {
          qDebug() << "Monitor not connected/enabled. Skipping refresh." << st_status << st_enabled;
          return;
        }

        getVCPValueAsync(vcpCode, [propertyLabel, labelText, &currentValue, range, increaseButton,
                                   decreaseButton](short newValue) {
          if (newValue != -1) {
            currentValue = newValue;
            handleButtonStates(currentValue, range, increaseButton, decreaseButton);
            propertyLabel->setText(labelText + QString::number(currentValue));
          }
        });
      });
  timer->start(Constants::Display::REFRESH_INTERVAL);

  return propertyWidget;
};

auto createModeWidget(short &currentMode, QWidget *brightnessWidget, QWidget *contrastWidget) {
  QWidget *modeWidget = new QWidget();
  QGridLayout *modeLayout = new QGridLayout(modeWidget);
  modeWidget->setLayout(modeLayout);

  // Using a pointer to persist beyond function scope
  auto modeButtons =
      std::make_shared<std::map<short, QPushButton *>>(std::map<short, QPushButton *>{
          {Constants::MCCS::VCPCode::Manufacturer::AcerXV272UV3::ModeValue::USER,
           new QPushButton("User")},
          {Constants::MCCS::VCPCode::Manufacturer::AcerXV272UV3::ModeValue::STANDARD,
           new QPushButton("Standard")},
          {Constants::MCCS::VCPCode::Manufacturer::AcerXV272UV3::ModeValue::ECO,
           new QPushButton("Eco")},
          {Constants::MCCS::VCPCode::Manufacturer::AcerXV272UV3::ModeValue::GRAPHICS,
           new QPushButton("Graphics")},
          {Constants::MCCS::VCPCode::Manufacturer::AcerXV272UV3::ModeValue::GAME_ACTION,
           new QPushButton("G-Action")},
          {Constants::MCCS::VCPCode::Manufacturer::AcerXV272UV3::ModeValue::GAME_RACING,
           new QPushButton("G-Racing")},
          {Constants::MCCS::VCPCode::Manufacturer::AcerXV272UV3::ModeValue::GAME_SPORTS,
           new QPushButton("G-Sports")},
          {Constants::MCCS::VCPCode::Manufacturer::AcerXV272UV3::ModeValue::HDR,
           new QPushButton("HDR")}});

  // Disable current mode button. Other monitors can report a value that has no button here.
  if (modeButtons->count(currentMode))
    (*modeButtons)[currentMode]->setEnabled(false);

  // Changing values in ECO / STD / Graphics will switch to the USER mode
  brightnessWidget->setEnabled(
      currentMode == Constants::MCCS::VCPCode::Manufacturer::AcerXV272UV3::ModeValue::USER ||
      currentMode >= Constants::MCCS::VCPCode::Manufacturer::AcerXV272UV3::ModeValue::GAME_ACTION);
  contrastWidget->setEnabled(
      currentMode == Constants::MCCS::VCPCode::Manufacturer::AcerXV272UV3::ModeValue::USER ||
      currentMode >= Constants::MCCS::VCPCode::Manufacturer::AcerXV272UV3::ModeValue::GAME_ACTION);

  auto changeMode = [brightnessWidget, contrastWidget, modeButtons, &currentMode](short newMode) {
    for (auto &kv : *modeButtons)
      kv.second->setEnabled(false);

    setVCPValueAsync(
        QString::number(Constants::MCCS::VCPCode::Manufacturer::AcerXV272UV3::Code::MODE, 16),
        newMode,
        [modeButtons, brightnessWidget, contrastWidget, &currentMode,
         newMode](int exitCode) mutable {
          QTimer::singleShot(0, [modeButtons, brightnessWidget, contrastWidget, &currentMode,
                                 newMode, exitCode]() {
            if (exitCode != 0) {
              qDebug() << "Failed to change the mode:" << exitCode;
            } else {
              qDebug() << "Mode changed successfully!";

              brightnessWidget->setEnabled(
                  newMode ==
                      Constants::MCCS::VCPCode::Manufacturer::AcerXV272UV3::ModeValue::USER ||
                  newMode >=
                      Constants::MCCS::VCPCode::Manufacturer::AcerXV272UV3::ModeValue::GAME_ACTION);
              contrastWidget->setEnabled(
                  newMode ==
                      Constants::MCCS::VCPCode::Manufacturer::AcerXV272UV3::ModeValue::USER ||
                  newMode >=
                      Constants::MCCS::VCPCode::Manufacturer::AcerXV272UV3::ModeValue::GAME_ACTION);

              currentMode = newMode;
            }

            for (auto &kv : *modeButtons) {
              kv.second->setEnabled(kv.first != currentMode);
            }
          });
        });
  };

  short i = 0, cols = 4;
  for (auto &[mode, button] : *modeButtons) {
    modeLayout->addWidget(button, i / cols, i % cols);
    i++;
    QObject::connect(button, &QPushButton::clicked, [mode, changeMode]() { changeMode(mode); });
  }

  return modeWidget;
}

// Input of the monitor that this PC is plugged into. It can't be read from the monitor.
const QString PC_INPUT_SETTING = "lg/pcInput";

QWidget *createInputWidget(QMenu *contextMenu) {
  QWidget *inputWidget = new QWidget();
  QHBoxLayout *inputLayout = new QHBoxLayout(inputWidget);

  const std::pair<const char *, short> inputs[] = {
      {"HDMI 1", Constants::LGInput::HDMI_1},
      {"HDMI 2", Constants::LGInput::HDMI_2},
      {"DP", Constants::LGInput::DISPLAY_PORT}};

  // Tray menu entry to choose this PC's input, placed above the last action (Quit)
  QMenu *pcInputMenu = new QMenu("This PC is on", contextMenu);
  contextMenu->insertMenu(contextMenu->actions().last(), pcInputMenu);
  auto *pcInputGroup = new QActionGroup(pcInputMenu); // only one can be ticked
  const int pcInput =
      QSettings("display-vcp", "display-vcp").value(PC_INPUT_SETTING, -1).toInt(); // -1: not chosen
  auto buttons = std::make_shared<std::map<short, QPushButton *>>();

  for (const auto &[label, value] : inputs) {
    QPushButton *button = new QPushButton(label);
    inputLayout->addWidget(button);
    QObject::connect(button, &QPushButton::clicked, [inputWidget, value]() {
      inputWidget->setEnabled(false); // one switch at a time

      auto *watcher = new QFutureWatcher<int>(inputWidget);
      QObject::connect(watcher, &QFutureWatcher<int>::finished, inputWidget,
                       [inputWidget, watcher]() {
                         inputWidget->setEnabled(true);
                         watcher->deleteLater();
                       });
      watcher->setFuture(QtConcurrent::run(setLGInput, value));
    });

    // The app is on screen only while the monitor shows this PC, so its input is the active one
    (*buttons)[value] = button;
    button->setEnabled(value != pcInput);

    QAction *action = pcInputMenu->addAction(label);
    action->setCheckable(true);
    action->setChecked(value == pcInput);
    pcInputGroup->addAction(action);
    QObject::connect(action, &QAction::triggered, [buttons, value]() {
      QSettings("display-vcp", "display-vcp").setValue(PC_INPUT_SETTING, value);
      for (auto &[input, inputButton] : *buttons)
        inputButton->setEnabled(input != value);
    });
  }

  return inputWidget;
}

int main(int argc, char *argv[]) {
  QApplication app(argc, argv);

  QString programName = "display-vcp";
  QString displayName = "Display VCP";
  QString programVersion = "0.2";
  QString programDescription = "Virtual Control Panel app to control display features "
                               "like brightness, contrast, etc. available on KDE system tray";

  QString lockFilePath = QDir::temp().filePath("display-vcp.lock");
  QLockFile lockFile(lockFilePath);
  if (!lockFile.tryLock(100)) {
    qDebug() << "Another instance is already running. Exiting.";
    QMessageBox::warning(nullptr, displayName, displayName + " is already running.");
    return 0;
  }

  // Application metadata
  KAboutData aboutData(programName, displayName, programVersion, programDescription,
                       KAboutLicense::Unknown);
  KAboutData::setApplicationData(aboutData);

  // Create a status notifier item (system tray icon)
  KStatusNotifierItem *trayIcon = new KStatusNotifierItem();
  trayIcon->setTitle(displayName);
  trayIcon->setToolTipTitle(displayName);
  trayIcon->setCategory(KStatusNotifierItem::Hardware);

  // Use a KDE icon name or path to your icon. See /usr/share/icons/
  trayIcon->setIconByName("monitor");
  trayIcon->setIconByName("video-display");
  trayIcon->setIconByName("video-display-symbolic");
  trayIcon->setIconByName("video-display-brightness");

  // Disable the default actions (including the default Quit action)
  trayIcon->setStandardActionsEnabled(false);

  short currentBrightness =
      getVCPValue(QString::number(Constants::MCCS::VCPCode::std::BRIGHTNESS, 16));
  if (currentBrightness == -1) {
    qDebug() << "Failed to get the current brightness!";
    currentBrightness = Constants::Display::Brightness::DEFAULT;
  }

  short currentContrast = getVCPValue(QString::number(Constants::MCCS::VCPCode::std::CONTRAST, 16));
  if (currentContrast == -1) {
    qDebug() << "Failed to get the current contrast!";
    currentContrast = Constants::Display::Contrast::DEFAULT;
  }

  short currentMode = getVCPValue(
      QString::number(Constants::MCCS::VCPCode::Manufacturer::AcerXV272UV3::Code::MODE, 16));

  if (currentMode == -1) {
    qDebug() << "Failed to get the current mode!";
    currentMode = Constants::MCCS::VCPCode::Manufacturer::AcerXV272UV3::ModeValue::USER;
  }

  trayIcon->setContextMenu(createContextMenu(currentBrightness, currentContrast, app));

#pragma region Main control UI

  CustomWidget *mainWidget = new CustomWidget();
  mainWidget->setWindowFlags(Qt::Tool | Qt::FramelessWindowHint);
  mainWidget->setFont(QFont("Monospace"));

  // Create a layout for the main widget
  QVBoxLayout *frameLayout = new QVBoxLayout(mainWidget);
  frameLayout->setContentsMargins(0, 0, 0, 0);
  mainWidget->setLayout(frameLayout);

  // Create a frame to contain the main layout
  QFrame *mainFrame = new QFrame(mainWidget);
  // FIXME: Using stylesheet causes rendering issues, when light / dark mode switches
  // mainFrame->setObjectName("mainFrame");
  // mainFrame->setStyleSheet("#mainFrame { border: 2px solid #FFD700; }");
  mainFrame->setFrameStyle(QFrame::Box | QFrame::Raised);
  mainFrame->setLineWidth(2);
  frameLayout->addWidget(mainFrame);

  // Create the main layout inside the frame
  QVBoxLayout *mainLayout = new QVBoxLayout(mainFrame);
  mainLayout->setContentsMargins(20, 20, 20, 20);
  mainFrame->setLayout(mainLayout);

  auto *headerWidget = new QWidget();
  QHBoxLayout *headerLayout = new QHBoxLayout(headerWidget);
  headerLayout->setContentsMargins(0, 0, 0, 0);
  headerWidget->setLayout(headerLayout);

  auto *dragButton1 = new windowDragButton(headerWidget, mainWidget);
  auto *dragButton2 = new windowDragButton(headerWidget, mainWidget);
  headerLayout->addWidget(dragButton1);
  headerLayout->addStretch();

  mainLayout->insertWidget(0, headerWidget);

  QTimer::singleShot(0, [dragButton1, dragButton2]() {
    dragButton1->raise();
    dragButton2->raise();
  });

  QLabel *titleLabel = new QLabel(displayName + " v" + programVersion);

  QFont titleFont = titleLabel->font();
  titleFont.setPointSize(14);
  titleFont.setBold(true);
  titleLabel->setFont(titleFont);

  headerLayout->addWidget(titleLabel);
  headerLayout->addStretch();
  headerLayout->addWidget(dragButton2);

  QWidget *brightnessWidget = createContinuousPropertyWidget(
      CURRENT_BRIGHTNESS_TEXT, currentBrightness, Constants::Display::Brightness::STEP,
      {Constants::Display::CONTINUOUS_FEATURE_MIN, Constants::Display::Brightness::MAX},
      QString::number(Constants::MCCS::VCPCode::std::BRIGHTNESS, 16));
  QWidget *contrastWidget = createContinuousPropertyWidget(
      CURRENT_CONTRAST_TEXT, currentContrast, Constants::Display::Contrast::STEP,
      {Constants::Display::CONTINUOUS_FEATURE_MIN, Constants::Display::Contrast::MAX},
      QString::number(Constants::MCCS::VCPCode::std::CONTRAST, 16));
  mainLayout->addWidget(brightnessWidget);
  mainLayout->addWidget(contrastWidget);

  QWidget *modeWidget = createModeWidget(currentMode, brightnessWidget, contrastWidget);

  mainLayout->addWidget(modeWidget);

  if (isLGDisplay())
    mainLayout->addWidget(createInputWidget(trayIcon->contextMenu()));

  // Okay button to dismiss the widget menu
  QWidget *okayWidget = new QWidget();
  mainLayout->addWidget(okayWidget);
  QHBoxLayout *okayLayout = new QHBoxLayout(okayWidget);
  okayWidget->setLayout(okayLayout);
  QPushButton *okayButton = new QPushButton("Okay");
  okayLayout->addWidget(okayButton);
  okayLayout->addStretch(); // flex space
  QObject::connect(okayButton, &QPushButton::clicked, [mainWidget]() { mainWidget->close(); });

#pragma endregion

  // Left-click on the tray icon
  // 1. Show main control UI
  QObject::connect(trayIcon, &KStatusNotifierItem::activateRequested, [mainWidget]() {
    if (mainWidget->isVisible()) {
      mainWidget->close();
      return;
    }

    mainWidget->show();
    mainWidget->move(QCursor::pos());

    // // Calculate the position to show the widget near the system tray icon
    // QRect screenGeometry = QGuiApplication::screenAt(QCursor::pos())->geometry();
    // QPoint cursorPos = QCursor::pos();
    // int x = cursorPos.x(), y = cursorPos.y();
    // // Adjust the position to ensure the widget is fully visible on the screen
    // if (x + mainWidget->width() > screenGeometry.right())
    //   x = screenGeometry.right() - mainWidget->width();
    // if (y + mainWidget->height() > screenGeometry.bottom())
    //   y = screenGeometry.bottom() - mainWidget->height();
    // mainWidget->move(x, y);

    mainWidget->setFocus(); // Ensure it has focus when shown
    mainWidget->activateWindow();
  });
  // 2. Show the context menu
  // QObject::connect(trayIcon, &KStatusNotifierItem::activateRequested, [trayIcon]() {
  //   // Show the context menu at the cursor position
  //   trayIcon->contextMenu()->popup(QCursor::pos());
  // });

  // Show the tray icon
  trayIcon->setStatus(KStatusNotifierItem::Active);

  return app.exec();
}

// meta object compiler
#include "main.moc"