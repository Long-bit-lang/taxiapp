#include "Style.h"
#include "BookingPage.h"
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QFormLayout>
#include <QLineEdit>
#include <QSpinBox>
#include <QComboBox>
#include <QRegularExpression> 
#include <QDoubleSpinBox>
#include <QPushButton>
#include <QLabel>
#include <QFrame>
#include <QMessageBox>
#include <QDateTime>
#include <QScrollArea>
#include <QTimer>
#include <QHash>
#include <QSet>

BookingPage::BookingPage(HeThongTaxi* ht, QWidget* parent)
    : QWidget(parent), heThong(ht) {

    auto* root = new QVBoxLayout(this);   // SỬA: phải là "this", không phải "rightCard" (rightCard chưa tồn tại ở đây)
    root->setContentsMargins(20, 16, 20, 16);

    auto* lblTitle = new QLabel("ĐẶT CHUYẾN XE", this);
    lblTitle->setObjectName("pageTitle");
    root->addWidget(lblTitle);
    root->addSpacing(10);

    auto* row = new QHBoxLayout();

    auto* leftCard = new QFrame(this);
    leftCard->setObjectName("card");
    auto* leftLay = new QVBoxLayout(leftCard);
    leftLay->addWidget(new QLabel("<b>Thông tin khách hàng</b>", leftCard));

    auto* form = new QFormLayout();
    txtTenKhach = new QLineEdit(leftCard);
    txtSdt = new QLineEdit(leftCard);
    txtDiemDon = new QLineEdit(leftCard);
    txtDiemDen = new QLineEdit(leftCard);

    spinKhoangCach = new QDoubleSpinBox(leftCard);
    spinKhoangCach->setRange(0.1, 200);
    spinKhoangCach->setValue(12.5);
    spinKhoangCach->setSuffix(" km");
    connect(spinKhoangCach, QOverload<double>::of(&QDoubleSpinBox::valueChanged),
            this, [this](double) { capNhatCuocDuKien(); });

    spinSoKhach = new QSpinBox(leftCard);
    spinSoKhach->setRange(1, 16);
    spinSoKhach->setValue(1);
    spinSoKhach->setSuffix(" khách");
    connect(spinSoKhach, QOverload<int>::of(&QSpinBox::valueChanged), this, &BookingPage::onTimTaxi);

    form->addRow("Họ tên khách hàng:", txtTenKhach);
    form->addRow("Số điện thoại:", txtSdt);
    form->addRow("Điểm đón:", txtDiemDon);
    form->addRow("Điểm đến:", txtDiemDen);
    form->addRow("Khoảng cách:", spinKhoangCach);
    form->addRow("Số khách:", spinSoKhach);
    leftLay->addLayout(form);

    auto* btnTim = new QPushButton("TÌM TAXI PHÙ HỢP", leftCard);
    btnTim->setObjectName("btnPrimary");
    btnTim->setMinimumHeight(46);
    connect(btnTim, &QPushButton::clicked, this, &BookingPage::onTimTaxi);
    leftLay->addSpacing(6);
    leftLay->addWidget(btnTim);
    leftLay->addStretch();

    auto* rightCard = new QFrame(this);
    rightCard->setObjectName("card");
    auto* rightLay = new QVBoxLayout(rightCard);
    rightLay->addWidget(new QLabel("<b>Danh sách taxi đề xuất</b>", rightCard));

    dsTaxiContainer = new QWidget();
    dsTaxiLayout = new QVBoxLayout(dsTaxiContainer);
    dsTaxiLayout->setSpacing(8);
    dsTaxiLayout->setAlignment(Qt::AlignTop);

    // Bọc danh sách taxi trong QScrollArea: danh sách tự cuộn bên trong khung
    // cố định thay vì đẩy tràn cả cửa sổ khi có nhiều taxi phù hợp
    auto* scrollDsTaxi = new QScrollArea(rightCard);
    scrollDsTaxi->setWidgetResizable(true);
    scrollDsTaxi->setFrameShape(QFrame::NoFrame);
    scrollDsTaxi->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    scrollDsTaxi->setWidget(dsTaxiContainer);
    rightLay->addWidget(scrollDsTaxi, 1);

    rightLay->addWidget(new QLabel("Chọn tài xế thực hiện:", rightCard));
    cbTaiXe = new QComboBox(rightCard);
    rightLay->addWidget(cbTaiXe);

    auto* fareRow = new QHBoxLayout();
    fareRow->addWidget(new QLabel("<b>Cước phí dự kiến:</b>", rightCard));
    fareRow->addStretch();
    lblCuocDuKien = new QLabel(rightCard);
    lblCuocDuKien->setStyleSheet("font-size: 18px; font-weight: bold; color: #4285C7;");
    fareRow->addWidget(lblCuocDuKien);
    rightLay->addLayout(fareRow);
    capNhatCuocDuKien();

    btnXacNhan = new QPushButton("XÁC NHẬN ĐẶT XE", rightCard);
    btnXacNhan->setObjectName("btnSuccess");
    btnXacNhan->setMinimumHeight(46);
    btnXacNhan->setEnabled(false);
    connect(btnXacNhan, &QPushButton::clicked, this, &BookingPage::onXacNhan);
    rightLay->addWidget(btnXacNhan);

    row->addWidget(leftCard, 1);
    row->addWidget(rightCard, 1);
    root->addLayout(row);

    // Trì hoãn lần nạp đầu tiên tới khi vòng lặp sự kiện đã hoàn tất bố cục
    // ban đầu, để QScrollArea có kích thước viewport hợp lệ trước khi được
    // nạp dữ liệu (tránh lỗi chỉ hiển thị đúng khi resize/full screen)
    QTimer::singleShot(0, this, [this]() { hienThiDanhSachTaxi(); });
}

void BookingPage::hienThiDanhSachTaxi() {
    QLayoutItem* item;
    while ((item = dsTaxiLayout->takeAt(0)) != nullptr) {
        delete item->widget();
        delete item;
    }
    bienSoDangChon.clear();
    btnXacNhan->setEnabled(false);
    cbTaiXe->clear();

    auto ds = heThong->taxi().timTaxiPhuHop(spinSoKhach->value());
    if (ds.empty()) {
        dsTaxiLayout->addWidget(new QLabel(
            "Không có taxi nào sẵn sàng và đủ chỗ cho số khách đã nhập.", dsTaxiContainer));
        return;
    }

    // Dựng tập tài xế / taxi đang bận trong 1 lượt duyệt để ưu tiên xe có sẵn tài xế rảnh
    QSet<QString> taiXeBan;
    QSet<QString> taxiBan;
    for (const auto& c : heThong->chuyenXe().layDanhSach()) {
        if (c.getTrangThai() == DANG_DI) {
            if (!c.getMaTaiXe().empty()) taiXeBan.insert(QString::fromStdString(c.getMaTaiXe()));
            taxiBan.insert(QString::fromStdString(c.getBienSoTaxi()));
        }
    }
    QHash<QString, const TaiXe*> txRanhMap;
    for (const auto& tx : heThong->taiXe().layDanhSach()) {
        QString ma = QString::fromStdString(tx.getMaTX());
        if (tx.getTrangThai() == DANG_HOAT_DONG && !taiXeBan.contains(ma)) {
            txRanhMap.insert(ma, &tx);
        }
    }

    DanhSach<Cap<Taxi*, int>> coTaiXe;
    DanhSach<Cap<Taxi*, int>> chuaCoTaiXe;
    for (auto* t : ds) {
        if (taxiBan.contains(QString::fromStdString(t->getBienSo()))) continue;
        int demTx = 0;
        for (const auto& maTX : t->getDsMaTaiXe()) {
            auto it = txRanhMap.constFind(QString::fromStdString(maTX));
            if (it != txRanhMap.constEnd() &&
                hangBangLaiPhuHopSucChua(it.value()->getBangLai(), t->getSucChua())) {
                ++demTx;
            }
        }
        if (demTx > 0) coTaiXe.push_back(Cap<Taxi*, int>(t, demTx));
        else chuaCoTaiXe.push_back(Cap<Taxi*, int>(t, 0));
    }

    DanhSach<Cap<Taxi*, int>> dsUuTien;
    for (const auto& p : coTaiXe) dsUuTien.push_back(p);
    for (const auto& p : chuaCoTaiXe) dsUuTien.push_back(p);

    if (dsUuTien.empty()) {
        dsTaxiLayout->addWidget(new QLabel(
            "Không có taxi nào sẵn sàng và đủ chỗ cho số khách đã nhập.", dsTaxiContainer));
        return;
    }

    const int GIOI_HAN = 20;
    bool firstSet = false;
    int dem = 0;
    for (const auto& itemTx : dsUuTien) {
        if (++dem > GIOI_HAN) break;
        Taxi* t = itemTx.first;
        int soTxRanh = itemTx.second;
        QString bienSo = QString::fromStdString(t->getBienSo());
        auto* card = new QPushButton(dsTaxiContainer);
        card->setCheckable(true);
        card->setCursor(Qt::PointingHandCursor);
        card->setMinimumHeight(64);
        card->setProperty("bienSo", bienSo);
        QString txBadge = (soTxRanh > 0)
            ? QString("%1 tài xế rảnh").arg(soTxRanh)
            : QString("Chưa có tài xế rảnh");
        card->setText(QString("Biển số: %1   |   %2 chỗ   |   %3")
                      .arg(bienSo).arg(t->getSucChua()).arg(txBadge));
        card->setStyleSheet(
            "QPushButton { text-align: left; padding: 12px 16px; border: 1px solid #96948C;"
            " border-radius: 6px; background: white; font-size: 15px; }"
            "QPushButton:checked { border: 2px solid #4285C7; background: #DFEBF7; font-weight: bold; }"
        );
        connect(card, &QPushButton::clicked, this, [this, bienSo]() { chonTaxi(bienSo); });
        dsTaxiLayout->addWidget(card);

        if (!firstSet) { chonTaxi(bienSo); firstSet = true; }
    }
    if (dsUuTien.size() > GIOI_HAN) {
        auto* lblBot = new QLabel(
            QString("Đang hiển thị %1 / %2 taxi phù hợp (ưu tiên xe vừa chỗ & có sẵn tài xế rảnh).")
                .arg(GIOI_HAN).arg(dsUuTien.size()),
            dsTaxiContainer);
        lblBot->setStyleSheet("color:#96948C; padding:8px;");
        dsTaxiLayout->addWidget(lblBot);
    }
}

void BookingPage::capNhatCuocDuKien() {
    double cuoc = ChuyenXe::tinhCuocPhiTheoKm(spinKhoangCach->value());
    lblCuocDuKien->setText(dinhDangTien(cuoc));
}

void BookingPage::refresh() {
    hienThiDanhSachTaxi();
}

void BookingPage::chonTaxi(const QString& bienSo) {
    bienSoDangChon = bienSo;
    btnXacNhan->setEnabled(true);
    cbTaiXe->clear();
    for (int i = 0; i < dsTaxiLayout->count(); ++i) {
        auto* w = qobject_cast<QPushButton*>(dsTaxiLayout->itemAt(i)->widget());
        if (!w) continue;
        bool sel = (w->property("bienSo").toString() == bienSo);
        w->setChecked(sel);
    }
    
    Taxi* taxi = heThong->taxi().timTheoBienSo(bienSo.toStdString());
    if (taxi) {
        for (auto& maTX : taxi->getDsMaTaiXe()) {
            for (auto& tx : heThong->taiXe().layDanhSach()) {
                if (tx.getMaTX() == maTX && tx.getTrangThai() == DANG_HOAT_DONG && !heThong->chuyenXe().taiXeDangChay(maTX) && hangBangLaiPhuHopSucChua(tx.getBangLai(), taxi->getSucChua())) {
                    cbTaiXe->addItem(QString::fromStdString(tx.getHoTen()),
                                      QString::fromStdString(maTX));
                }
            }
        }
    }
    if (cbTaiXe->count() == 0) {
        cbTaiXe->addItem("(Chưa có tài xế phù hợp)", "");
        btnXacNhan->setEnabled(false);
    } else {
        btnXacNhan->setEnabled(true);
    }
}

void BookingPage::onTimTaxi() {
    hienThiDanhSachTaxi();
}

void BookingPage::onXacNhan() {
    if (bienSoDangChon.isEmpty()) return;
    QString tenKhach = txtTenKhach->text().trimmed();
    QString diemDon = txtDiemDon->text().trimmed();
    QString diemDen = txtDiemDen->text().trimmed();

    if (tenKhach.isEmpty()) {
        QMessageBox::warning(this, "Lỗi", "Vui lòng nhập họ tên khách hàng.");
        return;
    }
    static const QRegularExpression sdtRegex("^0[0-9]{9}$");
    QString sdtKhach = txtSdt->text();
    sdtKhach.remove(' ');
    if (!sdtRegex.match(sdtKhach).hasMatch()) {
        QMessageBox::warning(this, "Lỗi", "Số điện thoại khách hàng không hợp lệ.");
        return;
    }
    if (diemDon.isEmpty() || diemDen.isEmpty()) {
        QMessageBox::warning(this, "Lỗi", "Vui lòng nhập đầy đủ điểm đón và điểm đến.");
        return;
    }
    if (tenKhach.contains('|') || diemDon.contains('|') || diemDen.contains('|')) {
        QMessageBox::warning(this, "Lỗi", "Thông tin nhập không được chứa ký tự '|'.");
        return;
    }
    Taxi* taxi = heThong->taxi().timTheoBienSo(bienSoDangChon.toStdString());
    if (!taxi) return;

    if (!taxi->kiemTraSanSang() || heThong->chuyenXe().taxiDangChay(bienSoDangChon.toStdString())) {
        QMessageBox::warning(this, "Lỗi", "Taxi này hiện đang phục vụ chuyến khác, vui lòng chọn taxi khác.");
        hienThiDanhSachTaxi();
        return;
    }

    QString maTaiXeChon = cbTaiXe->currentData().toString();
    if (maTaiXeChon.isEmpty()) {
        QMessageBox::warning(this, "Lỗi", "Taxi này chưa có tài xế phù hợp để thực hiện chuyến.");
        return;
    }

    if (heThong->chuyenXe().taiXeDangChay(maTaiXeChon.toStdString())) {
        QMessageBox::warning(this, "Lỗi",
                             "Tài xế này hiện đang thực hiện một chuyến xe khác, vui lòng chọn tài xế khác.");
        chonTaxi(bienSoDangChon);
        return;
    }

    const TaiXe* taiXeChon = nullptr;
    for (auto& t : heThong->taiXe().layDanhSach()) {
        if (t.getMaTX() == maTaiXeChon.toStdString()) { taiXeChon = &t; break; }
    }
    if (!taiXeChon || taiXeChon->getTrangThai() != DANG_HOAT_DONG ||
        !hangBangLaiPhuHopSucChua(taiXeChon->getBangLai(), taxi->getSucChua())) {
        QMessageBox::warning(this, "Lỗi",
                             "Tài xế không đủ điều kiện hoặc không ở trạng thái hoạt động, vui lòng chọn tài xế khác.");
        chonTaxi(bienSoDangChon);
        return;
    }

    if (spinSoKhach->value() > taxi->getSucChua()) {
        QMessageBox::warning(this, "Lỗi",
                             QString("Taxi %1 chỉ chở tối đa %2 khách, không đủ chở %3 khách đã nhập.")
                                 .arg(bienSoDangChon).arg(taxi->getSucChua()).arg(spinSoKhach->value()));
        hienThiDanhSachTaxi();
        return;
    }

    std::string maChuyen = heThong->chuyenXe().sinhMaMoi();
    std::string thoiDiem = QDateTime::currentDateTime().toString("dd/MM/yyyy HH:mm").toStdString();
    ChuyenXe cx(maChuyen, tenKhach.toStdString(), sdtKhach.toStdString(),
                bienSoDangChon.toStdString(), thoiDiem, diemDon.toStdString(),
                diemDen.toStdString(), spinKhoangCach->value(), maTaiXeChon.toStdString());

    heThong->chuyenXe().themChuyen(cx);
    taxi->setSanSang(false);
    heThong->taxi().ghiFile();

    QMessageBox box(this);
    box.setWindowTitle("Thành công");
    box.setIcon(QMessageBox::Information);
    box.setText(QString("ĐẶT CHUYẾN XE THÀNH CÔNG\n\nMã chuyến xe: %1\nTaxi: %2\nCước phí dự kiến: %3")
                    .arg(QString::fromStdString(maChuyen), bienSoDangChon)
                    .arg(dinhDangTien(cx.getCuocPhi())));
    box.exec();

    txtTenKhach->clear();
    txtSdt->clear();
    txtDiemDon->clear();
    txtDiemDen->clear();

    hienThiDanhSachTaxi();
    emit chuyenXeThayDoi();
}
