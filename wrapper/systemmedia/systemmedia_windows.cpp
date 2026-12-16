// Windows: the System Media Transport Controls (the overlay media keys and the
// volume flyout show, with title, artist, cover and play / pause / next /
// previous), through C++/WinRT; and the Previous / Play / Next buttons under
// the taskbar icon's preview (ITaskbarList3).
#include "wrapper/systemmedia/systemmedia.h"

#include "wrapper/files/files.h"
#include "backend/library/track/track.h"
#include "backend/systemmedia/taskbarbuttons.h"
#include "wrapper/albumart/covercontroller.h"
#include "wrapper/player/playercontroller.h"
#include "wrapper/playlist/playlistcontroller.h"

#include <QAbstractNativeEventFilter>
#include <QColor>
#include <QDir>
#include <QFile>
#include <QFont>
#include <QGuiApplication>
#include <QImage>
#include <QPainter>
#include <QPointer>
#include <QStandardPaths>
#include <QThreadPool>
#include <QTimer>
#include <QWindow>

#include <functional>
#include <map>

#include <windows.h>
#include <commctrl.h>
#include <shobjidl.h>
#include <systemmediatransportcontrolsinterop.h>
#ifndef THBN_CLICKED
#define THBN_CLICKED 0x1800 // a taskbar preview button was clicked (Windows 7 on)
#endif
#include <winrt/Windows.Foundation.h>
#include <winrt/Windows.Media.h>
#include <winrt/Windows.Storage.h>
#include <winrt/Windows.Storage.Streams.h>

using namespace winrt::Windows::Media;
using winrt::Windows::Storage::StorageFile;
using winrt::Windows::Storage::Streams::RandomAccessStreamReference;

namespace {

winrt::hstring hs(const QString &text)
{
    return winrt::hstring(reinterpret_cast<const wchar_t *>(text.utf16()), uint32_t(text.size()));
}

// Every message to the app's windows passes `handle` first.
class MessageFilter : public QAbstractNativeEventFilter
{
public:
    std::function<bool(MSG *)> handle;

    bool nativeEventFilter(const QByteArray &eventType, void *message, qintptr *result) override
    {
        if (eventType != "windows_generic_MSG" || !handle(static_cast<MSG *>(message)))
            return false;
        *result = 0;
        return true;
    }
};

// Is the taskbar light (Settings > Personalisation > Colours)?
bool lightTaskbar()
{
    DWORD value = 0;
    DWORD size = sizeof(value);
    return RegGetValueW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize",
                        L"SystemUsesLightTheme", RRF_RT_REG_DWORD, nullptr, &value, &size) == ERROR_SUCCESS
           && value != 0;
}

} // namespace

struct SystemMedia::Impl
{
    PlayerController *player;
    PlaylistController *playlist;
    SystemMediaTransportControls controls{nullptr};
    winrt::event_token buttonToken{};
    QTimer updateTimer;
    QString coverSource; // the song whose cover is shown
    QString coverFile;   // its cover, saved for Windows to read

    // The taskbar preview's buttons
    HWND window = nullptr;
    UINT taskbarCreated = RegisterWindowMessageW(L"TaskbarButtonCreated");
    winrt::com_ptr<ITaskbarList3> taskbar;
    bool buttonsAdded = false;
    std::map<char32_t, HICON> icons; // by glyph, in the taskbar's colour
    MessageFilter filter;

    ~Impl() { dropIcons(); }

    void dropIcons()
    {
        for (const auto &[glyph, icon] : icons)
            DestroyIcon(icon);
        icons.clear();
    }

    HICON icon(char32_t glyph)
    {
        if (const auto found = icons.find(glyph); found != icons.end())
            return found->second;
        const int size = GetSystemMetrics(SM_CXSMICON);
        QImage image(size, size, QImage::Format_ARGB32_Premultiplied);
        image.fill(Qt::transparent);
        QPainter painter(&image);
        painter.setRenderHint(QPainter::TextAntialiasing);
        QFont font(QStringLiteral("Font Awesome 6 Free"));
        font.setWeight(QFont::Black);
        font.setPixelSize(size * 3 / 4);
        painter.setFont(font);
        painter.setPen(QColor::fromRgb(TaskbarButtons::iconColor(lightTaskbar())));
        painter.drawText(image.rect(), Qt::AlignCenter, QString::fromUcs4(&glyph, 1));
        painter.end();
        const HICON made = image.toHICON();
        icons.emplace(glyph, made);
        return made;
    }

    std::vector<THUMBBUTTON> thumbButtons()
    {
        std::vector<THUMBBUTTON> list;
        for (const TaskbarButton &b : TaskbarButtons::buttons(player->state() == PlayerController::Playing,
                                                              player->hasTrack())) {
            THUMBBUTTON t{};
            t.dwMask = THB_ICON | THB_TOOLTIP | THB_FLAGS;
            t.iId = UINT(b.action);
            t.hIcon = icon(b.glyph);
            const std::wstring tip = QString::fromStdString(b.tooltip).toStdWString();
            wcsncpy_s(t.szTip, ARRAYSIZE(t.szTip), tip.c_str(), _TRUNCATE);
            t.dwFlags = b.enabled ? THBF_ENABLED : THBF_DISABLED;
            list.push_back(t);
        }
        return list;
    }

    // Once the taskbar has the app's icon (TaskbarButtonCreated), and again
    // whenever Explorer restarts.
    void addButtons()
    {
        buttonsAdded = false;
        taskbar = nullptr;
        if (FAILED(CoCreateInstance(CLSID_TaskbarList, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(taskbar.put())))
            || FAILED(taskbar->HrInit())) {
            taskbar = nullptr;
            return;
        }
        std::vector<THUMBBUTTON> list = thumbButtons();
        buttonsAdded = SUCCEEDED(taskbar->ThumbBarAddButtons(window, UINT(list.size()), list.data()));
    }

    void updateButtons()
    {
        if (!buttonsAdded)
            return;
        std::vector<THUMBBUTTON> list = thumbButtons();
        taskbar->ThumbBarUpdateButtons(window, UINT(list.size()), list.data());
    }

    void watchWindow(HWND hwnd)
    {
        window = hwnd;
        // (Also when the app runs as administrator)
        ChangeWindowMessageFilterEx(window, taskbarCreated, MSGFLT_ALLOW, nullptr);
        ChangeWindowMessageFilterEx(window, WM_COMMAND, MSGFLT_ALLOW, nullptr);
        filter.handle = [this](MSG *msg) {
            if (msg->hwnd != window)
                return false;
            if (msg->message == taskbarCreated) {
                addButtons();
                return false;
            }
            if (msg->message == WM_SETTINGCHANGE) { // the taskbar's colour may have changed
                dropIcons();
                updateButtons();
                return false;
            }
            if (msg->message != WM_COMMAND || HIWORD(msg->wParam) != THBN_CLICKED)
                return false;
            switch (TaskbarButton::Action(LOWORD(msg->wParam))) {
            case TaskbarButton::Previous:
                playlist->previous();
                break;
            case TaskbarButton::PlayPause:
                playlist->playPause();
                break;
            case TaskbarButton::Next:
                playlist->next();
                break;
            }
            return true;
        };
        qApp->installNativeEventFilter(&filter);
        addButtons(); // (the taskbar may have the icon already)
    }
};

SystemMedia::SystemMedia(PlayerController *player, PlaylistController *playlist, QObject *parent)
    : QObject(parent)
    , m_impl(std::make_unique<Impl>())
{
    m_impl->player = player;
    m_impl->playlist = playlist;
    m_impl->updateTimer.setSingleShot(true);
    m_impl->updateTimer.setInterval(100);

    // The controls belong to a window: the app's, once it exists
    auto attach = [this] {
        if (m_impl->controls)
            return true;
        const QWindowList windows = QGuiApplication::topLevelWindows();
        if (windows.isEmpty())
            return false;
        if (!m_impl->window)
            m_impl->watchWindow(reinterpret_cast<HWND>(windows.constFirst()->winId()));
        try {
            auto interop = winrt::get_activation_factory<SystemMediaTransportControls, ISystemMediaTransportControlsInterop>();
            winrt::check_hresult(interop->GetForWindow(reinterpret_cast<HWND>(windows.constFirst()->winId()),
                                                       winrt::guid_of<SystemMediaTransportControls>(),
                                                       winrt::put_abi(m_impl->controls)));
        } catch (...) {
            m_impl->controls = nullptr;
            return true; // not available: give up quietly
        }
        auto &c = m_impl->controls;
        c.IsPlayEnabled(true);
        c.IsPauseEnabled(true);
        c.IsNextEnabled(true);
        c.IsPreviousEnabled(true);
        c.IsStopEnabled(true);
        c.DisplayUpdater().Type(MediaPlaybackType::Music);
        // Pressed on Windows' own thread: acted on in the app's
        QPointer<SystemMedia> self(this);
        m_impl->buttonToken = c.ButtonPressed([self](auto &&, const SystemMediaTransportControlsButtonPressedEventArgs &args) {
            const auto button = args.Button();
            QMetaObject::invokeMethod(qApp, [self, button] {
                if (!self)
                    return;
                Impl &impl = *self->m_impl;
                switch (button) {
                case SystemMediaTransportControlsButton::Play:
                    if (impl.player->hasTrack())
                        impl.player->play();
                    else
                        impl.playlist->playPause();
                    break;
                case SystemMediaTransportControlsButton::Pause:
                    impl.player->pause();
                    break;
                case SystemMediaTransportControlsButton::Stop:
                    impl.player->stop();
                    break;
                case SystemMediaTransportControlsButton::Next:
                    impl.playlist->next();
                    break;
                case SystemMediaTransportControlsButton::Previous:
                    impl.playlist->previous();
                    break;
                default:
                    break;
                }
            }, Qt::QueuedConnection);
        });
        m_impl->updateTimer.start();
        return true;
    };
    if (!attach()) {
        auto *retry = new QTimer(this);
        retry->setInterval(200);
        connect(retry, &QTimer::timeout, this, [retry, attach] {
            if (attach())
                retry->deleteLater();
        });
        retry->start();
    }

    // What is playing, and how
    connect(&m_impl->updateTimer, &QTimer::timeout, this, [this] {
        Impl &impl = *m_impl;
        impl.updateButtons();
        if (!impl.controls)
            return;
        try {
            switch (impl.player->state()) {
            case PlayerController::Playing:
                impl.controls.PlaybackStatus(MediaPlaybackStatus::Playing);
                break;
            case PlayerController::Paused:
                impl.controls.PlaybackStatus(MediaPlaybackStatus::Paused);
                break;
            default:
                impl.controls.PlaybackStatus(impl.player->hasTrack() ? MediaPlaybackStatus::Stopped
                                                                     : MediaPlaybackStatus::Closed);
            }
            auto updater = impl.controls.DisplayUpdater();
            const QString source = impl.player->source();
            const Track *track = impl.playlist->currentTrack();
            updater.Type(MediaPlaybackType::Music);
            auto music = updater.MusicProperties();
            music.Title(hs(track ? QString::fromStdString(track->title) : impl.player->title()));
            music.Artist(hs(track ? QString::fromStdString(track->artist) : QString()));
            music.AlbumTitle(hs(track ? QString::fromStdString(track->album) : QString()));
            updater.Update();
            impl.controls.IsEnabled(impl.player->hasTrack());

            // The cover: YouTube's thumbnail address, or the file's cover saved for Windows
            if (source == impl.coverSource)
                return;
            impl.coverSource = source;
            if (track && !track->thumbnailUrl.empty()) {
                updater.Thumbnail(RandomAccessStreamReference::CreateFromUri(
                    winrt::Windows::Foundation::Uri(hs(QString::fromStdString(track->thumbnailUrl)))));
                updater.Update();
                return;
            }
            updater.Thumbnail(nullptr);
            updater.Update();
            QPointer<SystemMedia> self(this);
            auto controls = impl.controls;
            QThreadPool::globalInstance()->start([self, controls, source] {
                const std::vector<unsigned char> data = CoverController::coverBytes(source.toStdString());
                if (data.empty())
                    return;
                const QString dir = Files::cacheDir();
                QDir().mkpath(dir);
                const QString file = dir + QStringLiteral("/media-controls-cover");
                QFile out(file);
                if (!out.open(QIODevice::WriteOnly | QIODevice::Truncate))
                    return;
                out.write(reinterpret_cast<const char *>(data.data()), qint64(data.size()));
                out.close();
                try {
                    winrt::init_apartment(winrt::apartment_type::multi_threaded);
                } catch (...) {
                }
                try {
                    const StorageFile storage = StorageFile::GetFileFromPathAsync(hs(QDir::toNativeSeparators(file))).get();
                    auto updater = controls.DisplayUpdater();
                    updater.Thumbnail(RandomAccessStreamReference::CreateFromFile(storage));
                    updater.Update();
                } catch (...) {
                }
            });
        } catch (...) {
        }
    });
    auto schedule = [this] { m_impl->updateTimer.start(); };
    connect(player, &PlayerController::stateChanged, this, schedule);
    connect(player, &PlayerController::sourceChanged, this, schedule);
    connect(playlist, &PlaylistController::currentChanged, this, schedule);
}

SystemMedia::~SystemMedia()
{
    qApp->removeNativeEventFilter(&m_impl->filter);
    if (m_impl->controls) {
        try {
            m_impl->controls.ButtonPressed(m_impl->buttonToken);
            m_impl->controls.IsEnabled(false);
        } catch (...) {
        }
    }
}
