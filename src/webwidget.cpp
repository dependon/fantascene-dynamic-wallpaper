/*
 * Copyright (C) 2020 ~ 2022 LiuMingHang.
 *
 * Author:     LiuMingHang <liuminghang0821@gmail.com>
 *
 * Maintainer: LiuMingHang <liuminghang0821@gmail.com>
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <http://www.gnu.org/licenses/>.
 */
#include "webwidget.h"
#include <QEvent>
#include <QMouseEvent>
#ifdef USE_WEBENGINE
webWidget::webWidget(QWidget *parent)
    : QWebEngineView(parent)
{

}
/**
 * @brief 加载网页或数据
 * @param url 地址
 */
void webWidget::load(const QUrl &url)
{
    QWebEngineView::load(url);
}
#elif defined(USE_WEBKIT)

webWidget::webWidget(QWidget *parent)
    : QWebView(parent)
{

}
/**
 * @brief 加载网页或数据
 * @param url 地址
 */
void webWidget::load(const QUrl &url)
{
    QWebView::load(url);
}

#else
webWidget::webWidget(QWidget *parent)
    : QWidget(parent)
{

}

/**
 * @brief 加载网页或数据
 * @param url 地址
 */
void webWidget::load(const QUrl &url)
{
    Q_UNUSED(url);
}
#endif


