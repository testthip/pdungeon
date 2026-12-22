// inventory.cpp - M3a: items on the floor, picking up, backpack window.
// Rules follow Pixel Dungeon (watabou, GPLv3): RegularLevel.createItems,
// Heap, Hero.actPickUp, Item.TIME_TO_* .
#include "gameview.h"
#include "terrain.h"
#include "rng.h"

#include <QPainter>
#include <QtCore/QStringList>

static const int SLOT = 52;              // inventory slot size on screen

// ------------------------------------------------------------------ floor items

// RegularLevel.createItems: 3 items, +1 while Random.Float() < 0.4
void GameView::spawnItems()
{
    int n = 3 + extraItems;
    while (Random::Float() < 0.4f)
        n++;
    for (int k = 0; k < n; k++) {
        int cell = -1;
        for (int tries = 0; tries < 200; tries++) {
            int c = Random::Int(Level::LENGTH);
            if (!level->passable[c] || level->avoid[c] || level->secret[c] || level->pit[c])
                continue;
            if (c == level->entrance || c == level->exit || heapAt(c) || inShop(c))
                continue;
            cell = c;
            break;
        }
        if (cell >= 0)
            dropItem(cell, randomFloorItem(depth));
    }
    // Dungeon.posNeeded / soeNeeded: about 2 strength potions every 5 floors
    // and 3 upgrade scrolls every 4 floors, so a whole game gets the same amount
    // Level.createItems: one food on every floor (ration 4 : pasty 1),
    // and the dew vial on one of floors 1-3
    int extra[4] = { Random::Int(5) ? IK_RATION : IK_PASTY, -1, -1, -1 };
    if (!vialPlaced && (depth >= 3 || Random::Int(4 - depth) == 0)) {
        extra[3] = IK_DEW_VIAL;
        vialPlaced = true;
    }
    if (Random::Int(5) < 2) extra[1] = IK_POTION_STRENGTH;
    if (Random::Int(4) < 3) extra[2] = IK_SCROLL_UPGRADE;
    for (int e = 0; e < 4; e++) {
        if (extra[e] < 0)
            continue;
        for (int tries = 0; tries < 200; tries++) {
            int c = Random::Int(Level::LENGTH);
            if (!level->passable[c] || level->avoid[c] || level->secret[c] || level->pit[c])
                continue;
            if (c == level->entrance || c == level->exit || inShop(c))
                continue;
            dropItem(c, Item(extra[e]));
            break;
        }
    }
}

Heap* GameView::heapAt(int cell)
{
    QList<Heap>& h = heaps();
    for (int i = 0; i < h.size(); i++)
        if (h[i].pos == cell)
            return &h[i];
    return 0;
}

static bool isDoorCell(const Level* lv, int c)
{
    int t = lv->map[c];
    return t == Terrain::DOOR || t == Terrain::OPEN_DOOR || t == Terrain::LOCKED_DOOR || t == Terrain::SECRET_DOOR;
}

void GameView::dropItem(int cell, const Item& itIn)
{
    const Item& it = itIn;
    // items never lie in a doorway: slide to the nearest ordinary floor cell
    if (level && cell >= 0 && cell < Level::LENGTH && isDoorCell(level, cell)) {
        int best = -1, bd = 99;
        for (int dy = -3; dy <= 3; dy++)
            for (int dx = -3; dx <= 3; dx++) {
                int x = cell % Level::WIDTH + dx, y = cell / Level::WIDTH + dy;
                if (x < 0 || y < 0 || x >= Level::WIDTH || y >= Level::WIDTH)
                    continue;
                int c = y * Level::WIDTH + x;
                if (!level->passable[c] || isDoorCell(level, c) || level->pit[c] || level->secret[c])
                    continue;
                int d = dx * dx + dy * dy;
                if (d < bd) { bd = d; best = c; }
            }
        if (best >= 0)
            cell = best;
    }
    Heap* h = heapAt(cell);
    if (!h) {
        Heap nh;
        nh.pos = cell;
        heaps().append(nh);
        h = &heaps().last();
    }
    // gold and stackable items merge with the same kind in the heap
    for (int i = 0; i < h->items.size(); i++) {
        if (h->items[i].stacksWith(it)) {
            h->items[i].quantity += it.quantity;
            return;
        }
    }
    h->items.append(it);
}

QString GameView::itemName(const Item& it) const
{
    QString n = QString::fromUtf8(itemInfo(it.kind).name);
    if (it.kind == IK_GOLD)
        return QString::fromUtf8("ทอง %1").arg(it.quantity);
    if (isWeapon(it.kind) || isArmor(it.kind)) {
        if (!it.known)
            return n + " ?";
        if (it.level > 0) n += QString(" +%1").arg(it.level);
        if (it.level < 0) n += QString(" %1").arg(it.level);
        return n;
    }
    if (it.kind == IK_DEW_VIAL)
        return n + QString(" %1/%2").arg(it.level).arg((int)DEW_VIAL_MAX);
    if (it.quantity > 1)
        n += QString(" x%1").arg(it.quantity);
    return n;
}

int GameView::itemImage(const Item& it) const
{
    if (isPotion(it.kind))                // colours / runes picked for this game
        return potionImage[it.kind - IK_POT_FIRST];
    if (isScroll(it.kind))
        return scrollImage[it.kind - IK_SCR_FIRST];
    return itemInfo(it.kind).image;
}

bool GameView::bagAdd(const Item& it)
{
    if (it.kind == IK_GOLD) {
        gold += (int)(it.quantity * goldMul + 0.5f);
        playSound(SND_GOLD);
        return true;
    }
    playSound(SND_ITEM, 80);
    if (it.kind == IK_SKELETON_KEY) { keySkel += it.quantity; return true; }
    if (it.kind == IK_IRON_KEY)     { keyIron += it.quantity; return true; }
    for (int i = 0; i < bag.size(); i++) {
        if (bag[i].stacksWith(it)) {
            bag[i].quantity += it.quantity;
            return true;
        }
    }
    if (bag.size() >= BAG_SIZE)
        return false;
    bag.append(it);
    return true;
}

// Hero.actPickUp: take everything you can carry from the heap you stand on
bool GameView::pickUp()
{
    int c = hero.cell();
    Heap* h = heapAt(c);
    if (!h)
        return false;
    QString bonesMsg = h->bones ? bonesText(h->bones) + QString::fromUtf8(" · ") : QString();
    QStringList got;
    bool full = false;
    for (int i = h->items.size() - 1; i >= 0; i--) {
        Item it = h->items[i];
        if (it.kind == IK_DEWDROP) {      // dew is used up as it is picked up
            takeDew(it);
            got << itemName(it);
            h->items.removeAt(i);
            continue;
        }
        if (bagAdd(it)) {
            got << itemName(it);
            h->items.removeAt(i);
        } else {
            full = true;
        }
    }
    if (h->items.isEmpty()) {
        QList<Heap>& hs = heaps();
        for (int i = 0; i < hs.size(); i++)
            if (hs[i].pos == c) { hs.removeAt(i); break; }
    }
    if (got.isEmpty() && full) {
        showMessage(QString::fromUtf8("กระเป๋าเต็ม · ทิ้งของบางอย่างก่อน"));
        return false;
    }
    QString msg = bonesMsg + QString::fromUtf8("เก็บ ") + got.join(", ");
    if (full)
        msg += QString::fromUtf8(" · กระเป๋าเต็ม เก็บไม่หมด");
    showMessage(msg);
    heroSpend(1.0f);                      // Item.TIME_TO_PICK_UP
    return true;
}

void GameView::drawHeaps(QPainter& p, int cx0, int cy0)
{
    QList<Heap>& hs = heaps();
    for (int i = 0; i < hs.size(); i++) {
        Heap& h = hs[i];
        if (fov[h.pos])
            h.seen = true;
        if (!h.seen || h.items.isEmpty())
            continue;
        int x = (h.pos % Level::WIDTH) * TILE - cx0;
        int y = (h.pos / Level::WIDTH) * TILE - cy0;
        if (x < -TILE || y < -TILE || x > width() || y > height())
            continue;
        itemSheet.draw(p, x, y, h.bones ? 0 : itemImage(h.items.last()), false);   // 0 = bones
    }
}

// ------------------------------------------------------------------ backpack window

enum { ACT_NONE = 0, ACT_USE, ACT_THROW, ACT_DROP, ACT_EQUIP, ACT_UNEQUIP, ACT_PLANT, ACT_SELL };

void GameView::openInventory()
{
    if (dead)
        return;
    if (exploring)
        stopExplore(QString::fromUtf8("หยุดสำรวจ"));
    autoFight = false;
    targetCell = -1;
    attackTarget = -1;
    throwKind = -1;
    invOpen = true;
    invMode = 0;
    invSel = bag.isEmpty() ? -1 : 0;
}

void GameView::closeInventory()
{
    if (invMode)
        showMessage(QString::fromUtf8("ยกเลิก · ม้วนยังอยู่ในกระเป๋า"));
    invMode = 0;
    invOpen = false;
}

QRect GameView::invSlotRect(int i) const
{
    const QRect& pn = invPanel;
    if (i == -1) return QRect(pn.left() + 12, pn.top() + 48, SLOT, SLOT);
    if (i == -2) return QRect(pn.left() + 12, pn.top() + 48 + SLOT + 6, SLOT, SLOT);
    int col = i % 5, row = i / 5;
    return QRect(pn.left() + 12 + SLOT + 18 + col * (SLOT + 4), pn.top() + 48 + row * (SLOT + 4), SLOT, SLOT);
}

Item* GameView::slotItem(int i)
{
    if (i == -1) return isWeapon(weapon.kind) ? &weapon : 0;
    if (i == -2) return isArmor(armor.kind) ? &armor : 0;
    if (i >= 0 && i < bag.size()) return &bag[i];
    return 0;
}

void GameView::drawInventory(QPainter& p)
{
    p.fillRect(rect(), QColor(0, 0, 0, 150));
    invPanel = QRect(10, 38, width() - 20, height() - 46);
    const QRect& pn = invPanel;
    p.fillRect(pn, QColor(48, 38, 28, 245));
    p.setPen(QColor(120, 95, 60));
    p.drawRect(pn.adjusted(0, 0, -1, -1));

    QString title = invMode ? QString::fromUtf8("เลือกของ: ") + QString::fromUtf8(itemInfo(invMode).name)
                            : QString::fromUtf8("กระเป๋า");
    drawCachedText(p, 12, QRect(pn.left() + 12, pn.top() + 4, 250, 36), title,
                   invMode ? QColor(140, 220, 255) : QColor(255, 230, 160), 19, true, Qt::AlignVCenter | Qt::AlignLeft);
    drawCachedText(p, 13, QRect(pn.left() + 260, pn.top() + 4, 250, 36),
                   QString::fromUtf8("ทอง %1 · แรง %2 · %3/%4 ช่อง").arg(gold).arg(heroStr).arg(bag.size()).arg((int)BAG_SIZE),
                   QColor(255, 215, 90), 14, false, Qt::AlignVCenter | Qt::AlignLeft);
    invCloseRect = QRect(pn.right() - 64, pn.top() + 4, 58, 34);
    p.fillRect(invCloseRect, QColor(120, 30, 30));
    drawCachedText(p, 18, invCloseRect, invMode ? QString::fromUtf8("ยกเลิก") : QString::fromUtf8("ปิด"),
                   Qt::white, 16, true, Qt::AlignCenter);

    QFont f = font();
    f.setPixelSize(13);
    f.setBold(true);
    p.setFont(f);
    for (int i = -2; i < BAG_SIZE; i++) {
        QRect r = invSlotRect(i);
        Item* it = slotItem(i);
        bool sel = (i == invSel);
        bool target = invMode && it && (isWeapon(it->kind) || isArmor(it->kind));
        QColor bg = sel ? QColor(150, 120, 60) : target ? QColor(40, 80, 110) : (i < 0 ? QColor(70, 60, 40) : QColor(30, 24, 18));
        p.fillRect(r, bg);
        if (!it)
            continue;
        if (it->known && it->cursed)
            p.fillRect(r.adjusted(2, 2, -2, -2), QColor(90, 20, 60));
        itemSheet.draw(p, r.left() + (SLOT - 32) / 2, r.top() + (SLOT - 32) / 2, itemImage(*it), false);
        QString corner;
        if (it->quantity > 1) corner = QString::number(it->quantity);
        else if ((isWeapon(it->kind) || isArmor(it->kind)) && it->known && it->level != 0)
            corner = it->level > 0 ? QString("+%1").arg(it->level) : QString::number(it->level);
        else if ((isWeapon(it->kind) || isArmor(it->kind)) && !it->known) corner = "?";
        if (!corner.isEmpty()) {
            p.setPen(Qt::black);
            p.drawText(r.adjusted(0, 0, -2, 0).translated(1, 1), Qt::AlignRight | Qt::AlignBottom, corner);
            p.setPen(it->strReq() > heroStr && (isWeapon(it->kind) || isArmor(it->kind)) ? QColor(255, 120, 100) : Qt::white);
            p.drawText(r.adjusted(0, 0, -2, 0), Qt::AlignRight | Qt::AlignBottom, corner);
        }
    }

    // details of the selected item
    int dx = invSlotRect(4).right() + 14;
    QRect info(dx, pn.top() + 48, pn.right() - dx - 10, 170);
    for (int b = 0; b < 4; b++) { invBtn[b] = QRect(); invBtnAct[b] = ACT_NONE; }
    Item* it = slotItem(invSel);
    if (invMode) {
        drawCachedText(p, 14, QRect(info.left(), info.top(), info.width(), 80),
                       QString::fromUtf8("แตะอาวุธหรือเกราะ (ช่องสีฟ้า) เพื่อใช้ม้วนนี้"),
                       QColor(140, 220, 255), 15, true, Qt::AlignLeft | Qt::AlignTop | Qt::TextWordWrap);
        return;
    }
    if (!it) {
        drawCachedText(p, 14, QRect(info.left(), info.top(), info.width(), 60),
                       bag.isEmpty() ? QString::fromUtf8("ยังไม่มีของ · เดินไปแตะของบนพื้นเพื่อเก็บ")
                                     : QString::fromUtf8("แตะช่องเพื่อดูของ"),
                       QColor(200, 190, 170), 14, false, Qt::AlignLeft | Qt::AlignTop | Qt::TextWordWrap);
        return;
    }
    const ItemInfo& ii = itemInfo(it->kind);
    drawCachedText(p, 14, QRect(info.left(), info.top(), info.width(), 26), itemName(*it),
                   QColor(255, 230, 160), 17, true, Qt::AlignLeft | Qt::AlignVCenter);
    QString desc;
    if (isWeapon(it->kind) || isArmor(it->kind)) {
        Item shown = *it;
        if (!it->known) shown.level = 0;
        if (isWeapon(it->kind))
            desc = QString::fromUtf8("ระดับ %1 · ดาเมจ %2-%3 · ใช้แรง %4. ")
                   .arg(ii.tier).arg(shown.minDamage()).arg(shown.maxDamage()).arg(shown.strReq());
        else
            desc = QString::fromUtf8("ระดับ %1 · กันดาเมจ 0-%2 · ใช้แรง %3. ")
                   .arg(ii.tier).arg(shown.armorDR()).arg(shown.strReq());
        desc += QString::fromUtf8(ii.desc);
        if (!it->known)
            desc += QString::fromUtf8(" · ยังไม่รู้ระดับ +/- และคำสาป");
        else if (it->cursed)
            desc += QString::fromUtf8(" · ต้องคำสาป!");
        if (shown.strReq() > heroStr)
            desc += QString::fromUtf8(" · หนักเกินไป (แรงคุณ %1) ตีพลาดบ่อยและช้าลง").arg(heroStr);
        if (invSel < 0)
            desc += QString::fromUtf8(" · (ใส่อยู่)");
    } else {
        desc = QString::fromUtf8(ii.desc);
    }
    drawCachedText(p, 15, QRect(info.left(), info.top() + 28, info.width(), 140), desc,
                   QColor(220, 210, 190), 13, false, Qt::AlignLeft | Qt::AlignTop | Qt::TextWordWrap);

    // buttons
    QStringList names;
    QList<int> acts;
    if (invSel < 0) {
        if (!it->cursed) { names << QString::fromUtf8("ถอด"); acts << ACT_UNEQUIP; }
    } else if (isPotion(it->kind)) {
        names << QString::fromUtf8("ดื่ม") << QString::fromUtf8("ปา") << QString::fromUtf8("ทิ้ง");
        acts << ACT_USE << ACT_THROW << ACT_DROP;
    } else if (isScroll(it->kind)) {
        names << QString::fromUtf8("อ่าน") << QString::fromUtf8("ทิ้ง");
        acts << ACT_USE << ACT_DROP;
    } else if (isSeed(it->kind)) {
        names << QString::fromUtf8("ปลูก") << QString::fromUtf8("ปา") << QString::fromUtf8("ทิ้ง");
        acts << ACT_PLANT << ACT_THROW << ACT_DROP;
    } else if (it->kind == IK_DEW_VIAL) {
        names << QString::fromUtf8("ดื่ม") << QString::fromUtf8("ทิ้ง");
        acts << ACT_USE << ACT_DROP;
    } else if (isFood(it->kind)) {
        names << QString::fromUtf8("กิน") << QString::fromUtf8("ทิ้ง");
        acts << ACT_USE << ACT_DROP;
    } else if (isMissile(it->kind)) {
        names << QString::fromUtf8("ปา") << QString::fromUtf8("ทิ้ง");
        acts << ACT_THROW << ACT_DROP;
    } else if (isWeapon(it->kind) || isArmor(it->kind)) {
        names << QString::fromUtf8("ใส่") << QString::fromUtf8("ทิ้ง");
        acts << ACT_EQUIP << ACT_DROP;
    } else {
        names << QString::fromUtf8("ทิ้ง");
        acts << ACT_DROP;
    }
    if (invSel >= 0 && inShop(hero.cell()) && itemPrice(*it) > 0) {
        names << QString::fromUtf8("ขาย %1").arg(itemPrice(*it));
        acts << ACT_SELL;
    }
    int n = names.size();
    if (n == 0)
        return;
    int by = pn.bottom() - 58;
    int bw = (info.width() - (n - 1) * 6) / n;
    for (int b = 0; b < n; b++) {
        invBtn[b] = QRect(info.left() + b * (bw + 6), by, bw, 48);
        invBtnAct[b] = acts[b];
        QColor c = acts[b] == ACT_DROP ? QColor(90, 70, 50) : acts[b] == ACT_THROW ? QColor(140, 70, 30)
                 : acts[b] == ACT_SELL ? QColor(150, 120, 30) : QColor(40, 110, 50);
        p.fillRect(invBtn[b], c);
        drawCachedText(p, b < 3 ? 16 + b : 23, invBtn[b], names[b], Qt::white, n > 3 ? 15 : 17, true, Qt::AlignCenter);
    }
}

void GameView::inventoryTap(const QPoint& pt)
{
    if (invCloseRect.contains(pt) || !invPanel.contains(pt)) {
        closeInventory();
        return;
    }
    for (int b = 0; b < 4; b++) {
        if (!invBtn[b].contains(pt))
            continue;
        switch (invBtnAct[b]) {
        case ACT_USE:     useSelected(); break;
        case ACT_THROW:   throwSelected(); break;
        case ACT_DROP:    dropSelected(); break;
        case ACT_EQUIP:   equipSelected(); break;
        case ACT_UNEQUIP: unequipSelected(); break;
        case ACT_SELL:    sellSelected(); break;
        case ACT_PLANT:
            if (invSel >= 0 && invSel < bag.size()) {
                int k = bag[invSel].kind;
                if (plantAt(hero.cell()) >= 0 || heapAt(hero.cell())) {
                    showMessage(QString::fromUtf8("ปลูกตรงนี้ไม่ได้"));
                    break;
                }
                if (--bag[invSel].quantity <= 0) {
                    bag.removeAt(invSel);
                    if (invSel >= bag.size()) invSel = bag.size() - 1;
                }
                invOpen = false;
                plantSeed(hero.cell(), k);
                heroSpend(1.0f);          // Seed.TIME_TO_PLANT
            }
            break;
        }
        return;
    }
    for (int i = -2; i < BAG_SIZE; i++) {
        if (!invSlotRect(i).contains(pt))
            continue;
        if (invMode) {
            applyToSelected(i);
            return;
        }
        if (slotItem(i))
            invSel = i;
        return;
    }
}

void GameView::useSelected()
{
    if (invSel < 0 || invSel >= bag.size())
        return;
    int kind = bag[invSel].kind;
    if (kind == IK_DEW_VIAL) {
        drinkDew();
        return;
    }
    if (kind == IK_SCROLL_IDENTIFY || kind == IK_SCROLL_UPGRADE) {
        invMode = kind;                   // pick the target next; the scroll is used then
        return;
    }
    if (--bag[invSel].quantity <= 0) {
        bag.removeAt(invSel);
        if (invSel >= bag.size())
            invSel = bag.size() - 1;
    }
    invOpen = false;
    float time = 1.0f;
    if (isPotion(kind)) {
        drinkPotion(kind);
    } else if (isScroll(kind)) {
        readScroll(kind);
    } else if (isFood(kind)) {
        eatFood(kind);
        time = 3.0f;                      // Food.TIME_TO_EAT
    }
    if (!dead)
        heroSpend(time);
}

void GameView::throwSelected()
{
    if (invSel < 0 || invSel >= bag.size())
        return;
    throwKind = bag[invSel].kind;
    throwSlot = invSel;
    invOpen = false;
    showMessage(QString::fromUtf8("แตะจุดที่จะปา %1 · แตะตัวละครเพื่อยกเลิก").arg(QString::fromUtf8(itemInfo(throwKind).name)));
}

void GameView::equipSelected()
{
    if (invSel < 0 || invSel >= bag.size())
        return;
    Item it = bag[invSel];
    Item& slot = isWeapon(it.kind) ? weapon : armor;
    bool hadOld = isWeapon(slot.kind) || isArmor(slot.kind);
    if (hadOld && slot.cursed) {
        showMessage(QString::fromUtf8("%1 ติดคำสาป ถอดไม่ได้").arg(itemName(slot)));
        return;
    }
    Item old = slot;
    slot = it;
    slot.known = true;                    // wearing it shows what it really is
    if (hadOld)
        bag[invSel] = old;                // the old one takes its place in the bag
    else
        bag.removeAt(invSel);
    QString msg = QString::fromUtf8("ใส่ ") + itemName(slot);
    if (slot.cursed)
        msg += QString::fromUtf8(" · ติดคำสาป! ถอดไม่ได้จนกว่าจะล้างคำสาป");
    else if (slot.strReq() > heroStr)
        msg += QString::fromUtf8(" · หนักเกินไปสำหรับแรง %1").arg(heroStr);
    showMessage(msg);
    invOpen = false;
    heroSpend(1.0f);
}

void GameView::unequipSelected()
{
    Item* it = slotItem(invSel);
    if (!it || invSel >= 0)
        return;
    if (it->cursed) {
        showMessage(QString::fromUtf8("ติดคำสาป ถอดไม่ได้"));
        return;
    }
    if (bag.size() >= BAG_SIZE) {
        showMessage(QString::fromUtf8("กระเป๋าเต็ม ถอดไม่ได้"));
        return;
    }
    bag.append(*it);
    showMessage(QString::fromUtf8("ถอด ") + itemName(*it));
    *it = Item();                         // empty hands / no armor
    invSel = bag.size() - 1;
    heroSpend(1.0f);
}

void GameView::dropSelected()
{
    if (invSel < 0 || invSel >= bag.size())
        return;
    Item it = bag[invSel];
    bag.removeAt(invSel);
    if (invSel >= bag.size())
        invSel = bag.size() - 1;
    dropItem(hero.cell(), it);
    heapAt(hero.cell())->seen = true;
    showMessage(QString::fromUtf8("ทิ้ง ") + itemName(it));
    invOpen = false;
    heroSpend(0.5f);                      // Item.TIME_TO_DROP
}
