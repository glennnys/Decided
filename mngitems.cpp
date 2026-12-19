#include "mngitems.h"
#include "ui_mngitems.h"
#include <QPropertyAnimation>

MngItems::MngItems(QWidget *parent)
    : QWidget(parent)
    , ui(new Ui::MngItems)
{
    ui->setupUi(this);

    editing_item = -1;
    connect(ui->search_item_entry, &QLineEdit::textChanged, this, &MngItems::set_item_display);
    connect(ui->search_item_refresh, &QPushButton::clicked, this, [this] {ui->search_item_entry->clear();});
    connect(ui->newBtn, &QPushButton::clicked, this, &MngItems::newItem);
    connect(ui->resetItemBtn, &QPushButton::clicked, this, &MngItems::cancel_item);
    connect(ui->addItemBtn, &QPushButton::clicked, this, &MngItems::add_item);
    connect(ui->delete_item_btn, &QPushButton::clicked, this, &MngItems::delete_item);
    connect(ui->existing_item_list, &QListWidget::itemClicked, this, &MngItems::change_selected);
    connect(ui->selected_item_list, &QListWidget::itemClicked, this, &MngItems::change_selected);
    connect(ui->existing_item_list, &QListWidget::itemDoubleClicked, this, &MngItems::select_item);
    connect(ui->selected_item_list, &QListWidget::itemDoubleClicked, this, &MngItems::deselect_item);
    connect(ui->editBtn, &QPushButton::clicked, this, &MngItems::edit_item);

    connect(ui->add_item_btn,    &QPushButton::clicked, this, &MngItems::select_item);
    connect(ui->remove_item_btn, &QPushButton::clicked, this, &MngItems::deselect_item);
    connect(ui->reset_item_list, &QPushButton::clicked, this, &MngItems::reset_selection);
    connect(ui->cancel_list_btn, &QPushButton::clicked, this, &MngItems::cancel_items);
    connect(ui->confirm_list_btn, &QPushButton::clicked, this, &MngItems::confirm_items);


    ui->item_widget->setMaximumHeight(0);
    load_items();
    set_item_display();
}

MngItems::~MngItems()
{
    delete ui;
}

void MngItems::cancel_changes()
{
    new_item_list = cur_item_list;

    set_item_display();
}

void MngItems::save_changes()
{
    QSqlDatabase activityDb = QSqlDatabase::database("activity");
    QSqlQuery query(activityDb);

    if (!query.exec("PRAGMA foreign_keys = ON")) {
        qWarning() << "Failed to enable foreign keys:"
                   << query.lastError();
    }

    //Items
    QList<int> toAdd;     // items to insert in DB
    QList<int> toRemove;  // items to delete from DB

    // Detect additions and updates
    for (auto key : new_item_list.keys()) {
        if (!cur_item_list.contains(key)) {
            toAdd.append(key); // new local item
        }
        else if (new_item_list[key] != cur_item_list[key]) {
            toAdd.append(key); // edited local item
        }
    }

    // Detect removals
    for (auto key : cur_item_list.keys()) {
        if (!new_item_list.contains(key)) {
            toRemove.append(key);
        }
    }

    activityDb.transaction();

    query.prepare("DELETE FROM Items "
                  "WHERE id = :id");

    for (const auto &id : std::as_const(toRemove)) {
        query.bindValue(":id", id);

        if (!query.exec()) {
            qInfo() << "Deletion failed:" << query.lastError();
            activityDb.rollback();
            return;
        }
    }

    query.prepare(
        "INSERT INTO Items (id, name, description) "
        "VALUES (:id, :name, :desc) "
        "ON CONFLICT(id) DO UPDATE SET "
        "name = excluded.name, "
        "description = excluded.description"
        );

    for (const auto &id : std::as_const(toAdd)) {
        query.bindValue(":id", id);
        query.bindValue(":name", new_item_list[id].name);
        query.bindValue(":desc", new_item_list[id].description);

        if (!query.exec()) {
            qInfo() << "Insert failed:" << query.lastError();
            activityDb.rollback();
            return;
        }
    }

    activityDb.commit(); // commit all inserts at once

    cur_item_list = new_item_list;
}

void MngItems::close()
{
    emit close_items();
}

void MngItems::cancel_items()
{
    selected_items = initial_items;
    set_item_display();
}

void MngItems::confirm_items()
{
    initial_items = selected_items;
    close();
}

void MngItems::set_item_display()
{
    ui->selected_item_list->clear();
    ui->existing_item_list->clear();

    for (auto [id, item] : new_item_list.asKeyValueRange())
    {
        if (item.name.toLower().contains(ui->search_item_entry->text().toLower()) || item.description.toLower().contains(ui->search_item_entry->text().toLower()))
        {
            QListWidgetItem *widgetItem = new QListWidgetItem(item.name);
            widgetItem->setToolTip(item.description);
            if (selected_items.contains(id)) ui->selected_item_list->addItem(widgetItem);
            else ui->existing_item_list->addItem(widgetItem);
        }
    }

    ui->selected_item_list->sortItems();
    ui->existing_item_list->sortItems();
}

void MngItems::load_items()
{
    QSqlDatabase activityDb = QSqlDatabase::database("activity");

    QSqlQuery query(activityDb);

    if (!query.exec("SELECT id, name, description FROM Items")) {
        qWarning() << "Query failed:" << query.lastError();
    } else {
        while (query.next()) {
            cur_item_list.insert(query.value(0).toInt(), {query.value(1).toString(), query.value(2).toString()});
        }
    }

    new_item_list = cur_item_list;
}

void MngItems::cancel_item()
{
    ui->item_name_entry->clear();
    ui->item_desc_entry->clear();

    ui->item_lbl->setText("New item");
    ui->addItemBtn->setText("Add");
    ui->addItemBtn->setIcon(QIcon::fromTheme(QIcon::ThemeIcon::ListAdd));
    ui->addItemBtn->setToolTip("Add the new item to the list");
    ui->cancel_item_btn->hide();

    editing_item = -1;

    set_item_display();
}

void MngItems::newItem()
{
    cancel_item();

    if (ui->item_widget->maximumHeight() == 0)
    {
        int start = 0;
        int end = this->height()/2;

        auto *animation = new QPropertyAnimation(ui->item_widget, "maximumHeight");
        animation->setDuration(250);
        animation->setStartValue(start);
        animation->setEndValue(end);
        animation->setEasingCurve(QEasingCurve::OutCubic);

        animation->start(QAbstractAnimation::DeleteWhenStopped);

        connect(animation, &QPropertyAnimation::finished, this, [this]() {
            ui->item_widget->setMaximumHeight(QWIDGETSIZE_MAX);
        });
    }
    else
    {
        int start = ui->item_widget->height();
        int end = 0;

        auto *animation = new QPropertyAnimation(ui->item_widget, "maximumHeight");
        animation->setDuration(250);
        animation->setStartValue(start);
        animation->setEndValue(end);
        animation->setEasingCurve(QEasingCurve::OutCubic);

        animation->start(QAbstractAnimation::DeleteWhenStopped);
    }
}

void MngItems::add_item()
{
    const int id = editing_item;
    const QString name = ui->item_name_entry->text();
    const QString desc = ui->item_desc_entry->document()->toPlainText();

    if (name == ""){
        QMessageBox::warning(
            this,
            tr("Decided"),
            tr("An item without a name cannot exist.") );
        return;
    }

    if (id>0)
    {
        auto item = new_item_list.find(id);
        if (item == new_item_list.end())
            return;

        bool selected = selected_items.contains(id);
        QListWidgetItem *list_item = selected ? ui->selected_item_list->findItems(item->name, Qt::MatchExactly)[0] : ui->existing_item_list->findItems(item->name, Qt::MatchExactly)[0];

        item->name = name;
        item->description = desc;


        if (list_item)
        {
            list_item->setText(name);
            list_item->setToolTip(desc);
        }

        if (selected) ui->selected_item_list->sortItems();
        else ui->existing_item_list->sortItems();

    } else {
        if (find_same_name(name, new_item_list) != -1){
            QMessageBox::warning(
                this,
                tr("Decided"),
                tr("Unable to add item. Another item with that name already exists. And we don't want any posers, eh?") );
            return;
        }

        Item item(name, desc);

        const int new_id = generate_id(cur_item_list.keys(), new_item_list.keys());
        new_item_list.insert(new_id, item);

        auto *list_item = new QListWidgetItem(name);
        list_item->setToolTip(desc);
        ui->existing_item_list->addItem(list_item);

        ui->existing_item_list->sortItems();
    }

    newItem();
}

void MngItems::delete_item()
{
    auto item = ui->existing_item_list->currentItem();
    if (!item) return;

    QMessageBox msgBox(this);
    msgBox.setIcon(QMessageBox::Warning);
    msgBox.setText("Are you sure you want to delete \"" + item->text() + "\"?");
    msgBox.setStandardButtons(QMessageBox::Cancel | QMessageBox::Ok);
    msgBox.setDefaultButton(QMessageBox::Cancel);
    int ret = msgBox.exec();

    switch (ret) {
    case QMessageBox::Ok:
        if (new_item_list.remove(find_same_name(item->text(), new_item_list))) {
            ui->existing_item_list->takeItem(ui->existing_item_list->currentRow());
        } else {
            qWarning() << "Couldn't remove item";
        }

        cancel_item();
        return;
    case QMessageBox::Cancel:
        return;
    default:
        break;
    }
}

void MngItems::change_selected(QListWidgetItem *list_item)
{
    if (ui->existing_item_list->currentItem() == list_item)
    {
        ui->selected_item_list->clearSelection();
    }
    else
    {
        ui->existing_item_list->clearSelection();
    }
}

void MngItems::edit_item()
{

    QListWidgetItem *list_item = ui->existing_item_list->currentItem();
    if (!list_item){
        list_item = ui->selected_item_list->currentItem();

        if (!list_item) return;
    }


    int item_id = find_same_name(list_item->text(), new_item_list);

    if (item_id < 0) return;
    if (ui->item_widget->maximumHeight() == 0) newItem();

    ui->item_lbl->setText("Edit item");
    ui->addItemBtn->setText("Edit");
    ui->addItemBtn->setIcon(QIcon::fromTheme(QIcon::ThemeIcon::DocumentProperties));
    ui->addItemBtn->setToolTip("Edit the item");
    ui->cancel_item_btn->show();

    ui->item_name_entry->setText(new_item_list[item_id].name);
    ui->item_desc_entry->setText(new_item_list[item_id].description);

    editing_item = item_id;
}

void MngItems::select_item()
{
    if (!ui->existing_item_list->currentItem()) return;

    // remove item from unselected list view and list
    auto selected_item = ui->existing_item_list->takeItem(ui->existing_item_list->currentRow());
    int item_id = find_same_name(selected_item->text(), new_item_list);

    // add item to selected list view
    ui->selected_item_list->addItem(selected_item);
    ui->selected_item_list->sortItems();

    // add item to selected list
    selected_items.insert(item_id);

    set_item_display();
}

void MngItems::deselect_item()
{
    if (!ui->selected_item_list->currentItem()) return;

    // remove item from selected list view and list
    auto deselected_item = ui->selected_item_list->takeItem(ui->selected_item_list->currentRow());
    int item_id = find_same_name(deselected_item->text(), new_item_list);

    // add item to existing list view
    ui->existing_item_list->addItem(deselected_item);
    ui->existing_item_list->sortItems();

    // remove item from selected list
    selected_items.remove(item_id);

    set_item_display();
}

void MngItems::reset_selection()
{
    ui->selected_item_list->clear();

    selected_items.clear();

    set_item_display();
}
