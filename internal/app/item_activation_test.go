package app

import (
	"github.com/dsc1025/cg-server/internal/character"
	"github.com/dsc1025/cg-server/internal/game"
	"github.com/dsc1025/cg-server/internal/resource"
	"strings"
	"testing"
)

func TestBattleItemDispatch(t *testing.T) {
	s, v, use := cardFixture(t, "IuBA")
	item := v.login.Items[8]
	if result, out := use(100); result != failed || out != "" || item.Fields[9] != 2 {
		t.Fatal("missing encounter callback", result, out)
	}
	s.cfg.data.Maps[resource.Location{Floor: 777}] = &resource.Map{Width: 10, Height: 10}
	item.Fields[46], item.Fields[47], v.login.State.ChatVolume = 2, 3, 3
	target := s.observer(s.links[1])
	if !s.world.Objects.Move(target.presence.Object, game.Cell{Floor: 1, X: 41, Y: 30}) {
		t.Fatal("position target")
	}
	target.login.State.X, s.links[1].recipient.X = 41, 41
	calls := 0
	s.itemEncounter = func(other *player, kind int) {
		if other != target || kind != 1 {
			t.Fatal("wrong encounter")
		}
		calls++
	}
	if result, _ := use(101); result != handled || calls != 0 {
		t.Fatal("missing marker")
	}
	if _, ok := s.world.Objects.Add(game.Object{Fields: [12]int32{2, 1, 0, 2, 3, 777}}); !ok {
		t.Fatal("marker")
	}
	for _, handler := range []string{"ITEM_useSeal", "IuSl", "ITEM_useMagicAttack", "IuMA", "ITEM_useBomb", "IuBb", "ITEM_guildmon", "IuGM"} {
		item.Text[7] = handler
		for _, battle := range []bool{true, false} {
			v.walk.battle = battle
			if result, out := use(102); result != handled || out != "" || calls != 0 || item.Fields[9] != 2 {
				t.Fatal(handler, battle, result, out, calls)
			}
		}
	}
	item.Text[7] = "IuBA"
	target.walk.battle = true
	if result, _ := use(103); result != handled || calls != 0 {
		t.Fatal("busy target")
	}
	target.walk.battle = false
	if result, out := use(104); result != handled || out != "" || calls != 1 || v.login.Items[8] != item || item.Fields[9] != 2 {
		t.Fatal("encounter", result, out, calls)
	}
}

func TestPeriodicItemDispatch(t *testing.T) {
	s, v, use := cardFixture(t, "IuPE")
	p := s.links[0]
	s.cfg.messages[1360], s.cfg.messages[1361], s.cfg.messages[1362], s.cfg.messages[1363] = "active", "other", "start", "%s end"
	s.cfg.messages[523] = "unknown"
	item := v.login.Items[8]
	item.Fields[45], item.Fields[46] = 22, 1
	v.periodicTime = 100
	for _, handler := range []string{"IuMs", "ITEM_useMystery", "IuMsextra", "IuPEextra"} {
		item.Text[7] = handler
		result, out := use(100)
		if strings.HasSuffix(handler, "extra") {
			if result != handled || out != textPacket("Zd", "unknown") {
				t.Fatal(handler, result, out)
			}
		} else if result != failed || out != "" {
			t.Fatal(handler, result, out)
		}
		if item.Fields[47] != 0 || item.Fields[9] != 2 || v.login.Items[8] != item {
			t.Fatal("unexpected activation")
		}
	}
	item.Text[7] = "IuPE"
	if result, out := use(100); result != handled || out != textPacket("Zd", "start")+periodicStatus(&v.login) || item.Fields[47] != 1 {
		t.Fatal("enable", result, out)
	}
	if result, out := use(101); result != handled || out != textPacket("Zd", "active") {
		t.Fatal("repeat", result, out)
	}
	if !s.world.EditAssets(v.presence, &v.login, func(l *character.Login) bool {
		second := *item
		second.Fields[47] = 0
		l.Items[8], l.Items[9] = &second, item
		return true
	}) {
		t.Fatal("second item")
	}
	if result, out := use(102); result != handled || out != textPacket("Zd", "other") || v.login.Items[8].Fields[47] != 0 {
		t.Fatal("second activation", result, out)
	}
	s.tickPeriodic(p, v, 160)
	if item.Fields[46] != 1 {
		t.Fatal("early decrement")
	}
	s.tickPeriodic(p, v, 161)
	s.tickPeriodic(p, v, 161)
	if item.Fields[46] != 0 || item.Fields[58] != 0x1ab404 || v.login.Items[9] != item {
		t.Fatal("tick")
	}
	s.tickPeriodic(p, v, 222)
	if v.login.Items[9] != nil || v.login.Items[8] == nil || periodicSlot(&v.login) != -1 || len(v.presence.Items) != 1 {
		t.Fatal("expiry")
	}
}

func TestPeriodicOutsideFirstPage(t *testing.T) {
	s, v, use := cardFixture(t, "IuPE")
	p := s.links[0]
	v.periodicTime = 100
	if !s.world.EditAssets(v.presence, &v.login, func(l *character.Login) bool {
		l.State.ItemLimit = 48
		l.Items = append(l.Items, make([]*character.Item, 20)...)
		l.Items[8].Fields[45] = 22
		active := *l.Items[8]
		active.Fields[46], active.Fields[47] = 5, 1
		l.Items[28] = &active
		return l.Recalculate(s.cfg.data, s.cfg.primary) == nil
	}) {
		t.Fatal("expanded inventory")
	}
	s.tickPeriodic(p, v, 160)
	if !v.login.Status.PeriodicActive || v.periodicTime != 100 {
		t.Fatal("early reset")
	}
	s.tickPeriodic(p, v, 161)
	if v.login.Status.PeriodicActive || v.periodicTime != 161 || v.login.Items[28].Fields[46] != 5 {
		t.Fatal("first page scan")
	}
	if result, _ := use(162); result != handled || v.login.Items[8].Fields[47] != 1 || !v.login.Status.PeriodicActive {
		t.Fatal("reactivation", result)
	}
}
