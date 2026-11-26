#ifndef MNGITEMS_H
#define MNGITEMS_H

#include <QWidget>
#include <QHash>
#include <qlistwidget.h>
#include "utils.h"

namespace Ui {
class MngItems;
}

class MngItems : public QWidget
{
    Q_OBJECT

public:
    explicit MngItems(QWidget *parent = nullptr);
    ~MngItems();

    QHash<int, Item> cur_item_list, new_item_list;
    int editing_item;
    QSet<int> initial_items, selected_items;

    void cancel_changes();
    void save_changes();

    void set_item_display();

    void reset_selection();
    void cancel_item();

private:
    Ui::MngItems *ui;

    void load_items();
    void add_item();
    void delete_item();
    void edit_item();

    void select_item();
    void deselect_item();

    void close();
    void cancel_items();
    void change_selected(QListWidgetItem *list_item);
    void newItem();
    void confirm_items();
signals:
    void close_items();
};

#endif // MNGITEMS_H
