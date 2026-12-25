/*
 * tst_filefilters - 文件选择器预设过滤器（图片/动图支持）单测
 */
#include <QtTest>
#include <QStringList>

#include "runtime/slideshow.h"
#include "utils/inpagefilepicker.h"

using Preset = InPageUi::FileRequest::Preset;
using Group = InPageUi::FileRequest::FilterGroup;

namespace {

QStringList allPatterns(const QList<Group> &groups)
{
    QStringList patterns;
    for (const Group &g : groups)
        patterns += g.patterns;
    return patterns;
}

bool groupHasPattern(const Group &group, const QString &pattern)
{
    return group.patterns.contains(pattern);
}

bool anyGroupHasPattern(const QList<Group> &groups, const QString &pattern)
{
    for (const Group &g : groups) {
        if (g.patterns.contains(pattern))
            return true;
    }
    return false;
}

} // namespace

class TstFileFilters : public QObject
{
    Q_OBJECT

private slots:
    void wallpaperPresetSupportsVideosAndImages();
    void importPresetSupportsVideosAndImages();
    void uploadPresetStaysVideoOnly();
    void thumbnailPresetSupportsAllImages();
    void otherPresetsUnchanged();
    void imagePatternsMatchSlideshowSuffixes();
};

void TstFileFilters::wallpaperPresetSupportsVideosAndImages()
{
    const QList<Group> groups = InPageFileCard::presetFilters(Preset::WallpaperVideo);
    QVERIFY(groups.size() >= 4);

    // 默认分组同时包含视频与图片/动图
    const Group &combined = groups.at(0);
    QVERIFY(!combined.label.isEmpty());
    QVERIFY(groupHasPattern(combined, QStringLiteral("*.mp4")));
    QVERIFY(groupHasPattern(combined, QStringLiteral("*.mkv")));
    QVERIFY(groupHasPattern(combined, QStringLiteral("*.webm")));
    QVERIFY(groupHasPattern(combined, QStringLiteral("*.png")));
    QVERIFY(groupHasPattern(combined, QStringLiteral("*.jpg")));
    QVERIFY(groupHasPattern(combined, QStringLiteral("*.jpeg")));
    QVERIFY(groupHasPattern(combined, QStringLiteral("*.gif")));
    QVERIFY(groupHasPattern(combined, QStringLiteral("*.webp")));
    QVERIFY(groupHasPattern(combined, QStringLiteral("*.apng")));
    QVERIFY(groupHasPattern(combined, QStringLiteral("*.bmp")));
    QVERIFY(groupHasPattern(combined, QStringLiteral("*.svg")));
    QVERIFY(groupHasPattern(combined, QStringLiteral("*.mng")));

    // 第二组仅视频，第三组仅图片
    const Group &videos = groups.at(1);
    QVERIFY(groupHasPattern(videos, QStringLiteral("*.mp4")));
    QVERIFY(!groupHasPattern(videos, QStringLiteral("*.png")));
    QVERIFY(!groupHasPattern(videos, QStringLiteral("*.gif")));

    const Group &images = groups.at(2);
    QVERIFY(groupHasPattern(images, QStringLiteral("*.png")));
    QVERIFY(groupHasPattern(images, QStringLiteral("*.gif")));
    QVERIFY(groupHasPattern(images, QStringLiteral("*.webp")));
    QVERIFY(groupHasPattern(images, QStringLiteral("*.apng")));
    QVERIFY(!groupHasPattern(images, QStringLiteral("*.mp4")));

    // 最后一组为全部文件
    QVERIFY(groupHasPattern(groups.last(), QStringLiteral("*")));

    QCOMPARE(InPageFileCard::presetMode(Preset::WallpaperVideo),
             InPageUi::FileRequest::Mode::OpenFile);
    QVERIFY(!InPageFileCard::presetTitle(Preset::WallpaperVideo).isEmpty());
}

void TstFileFilters::importPresetSupportsVideosAndImages()
{
    const QList<Group> groups = InPageFileCard::presetFilters(Preset::ImportVideos);
    QVERIFY(anyGroupHasPattern(groups, QStringLiteral("*.mp4")));
    QVERIFY(anyGroupHasPattern(groups, QStringLiteral("*.png")));
    QVERIFY(anyGroupHasPattern(groups, QStringLiteral("*.gif")));
    QVERIFY(anyGroupHasPattern(groups, QStringLiteral("*.webp")));
    QVERIFY(anyGroupHasPattern(groups, QStringLiteral("*.apng")));
    QVERIFY(anyGroupHasPattern(groups, QStringLiteral("*")));
    QCOMPARE(InPageFileCard::presetMode(Preset::ImportVideos),
             InPageUi::FileRequest::Mode::OpenFiles);
    QVERIFY(!InPageFileCard::presetTitle(Preset::ImportVideos).isEmpty());
}

void TstFileFilters::uploadPresetStaysVideoOnly()
{
    const QList<Group> groups = InPageFileCard::presetFilters(Preset::UploadVideo);
    QVERIFY(anyGroupHasPattern(groups, QStringLiteral("*.mp4")));
    QVERIFY(anyGroupHasPattern(groups, QStringLiteral("*")));
    QVERIFY(!anyGroupHasPattern(groups, QStringLiteral("*.png")));
    QVERIFY(!anyGroupHasPattern(groups, QStringLiteral("*.gif")));
    QVERIFY(!anyGroupHasPattern(groups, QStringLiteral("*.webp")));
    QVERIFY(!anyGroupHasPattern(groups, QStringLiteral("*.apng")));
    QCOMPARE(InPageFileCard::presetMode(Preset::UploadVideo),
             InPageUi::FileRequest::Mode::OpenFile);
}

void TstFileFilters::thumbnailPresetSupportsAllImages()
{
    const QList<Group> groups = InPageFileCard::presetFilters(Preset::ThumbnailImage);
    QVERIFY(groups.size() >= 2);
    const Group &images = groups.first();
    const QStringList required = {
        QStringLiteral("*.png"), QStringLiteral("*.jpg"), QStringLiteral("*.jpeg"),
        QStringLiteral("*.bmp"), QStringLiteral("*.webp"), QStringLiteral("*.gif"),
        QStringLiteral("*.apng"), QStringLiteral("*.svg"), QStringLiteral("*.tif"),
        QStringLiteral("*.tiff"), QStringLiteral("*.mng")
    };
    for (const QString &pattern : required)
        QVERIFY2(groupHasPattern(images, pattern), qPrintable(pattern));
    QVERIFY(!groupHasPattern(images, QStringLiteral("*.mp4")));
    QVERIFY(anyGroupHasPattern(groups, QStringLiteral("*")));
    QCOMPARE(InPageFileCard::presetMode(Preset::ThumbnailImage),
             InPageUi::FileRequest::Mode::OpenFile);
}

void TstFileFilters::otherPresetsUnchanged()
{
    const QList<Group> app = InPageFileCard::presetFilters(Preset::ApplicationFile);
    QCOMPARE(app.size(), 1);
    QCOMPARE(app.first().patterns, QStringList() << QStringLiteral("*.desktop"));

    QVERIFY(InPageFileCard::presetFilters(Preset::SteamDirectory).isEmpty());
    QVERIFY(InPageFileCard::presetFilters(Preset::Custom).isEmpty());

    QCOMPARE(InPageFileCard::presetMode(Preset::SteamDirectory),
             InPageUi::FileRequest::Mode::ExistingDirectory);
    QCOMPARE(InPageFileCard::presetMode(Preset::Custom),
             InPageUi::FileRequest::Mode::OpenFile);
    QCOMPARE(InPageFileCard::presetMode(Preset::ApplicationFile),
             InPageUi::FileRequest::Mode::OpenFile);

    const Preset presets[] = {
        Preset::WallpaperVideo, Preset::ImportVideos, Preset::ThumbnailImage,
        Preset::UploadVideo, Preset::SteamDirectory, Preset::ApplicationFile, Preset::Custom
    };
    for (Preset p : presets)
        QVERIFY(!InPageFileCard::presetTitle(p).isEmpty());
}

void TstFileFilters::imagePatternsMatchSlideshowSuffixes()
{
    const QList<Group> groups = InPageFileCard::presetFilters(Preset::WallpaperVideo);
    QVERIFY(groups.size() >= 3);
    const Group &images = groups.at(2);
    const QStringList suffixes = Slideshow::supportedImageSuffixes();
    QCOMPARE(images.patterns.size(), suffixes.size());
    for (const QString &suffix : suffixes)
        QVERIFY2(groupHasPattern(images, QStringLiteral("*.") + suffix), qPrintable(suffix));

    // 默认组合分组 = 视频模式 + 图片模式，无重复漏项
    const Group &combined = groups.at(0);
    QCOMPARE(combined.patterns.size(), groups.at(1).patterns.size() + images.patterns.size());
    QVERIFY(allPatterns(groups).contains(QStringLiteral("*.png")));
}

QTEST_MAIN(TstFileFilters)
#include "tst_filefilters.moc"
