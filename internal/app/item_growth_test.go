package app

import (
	"github.com/dsc1025/cg-server/internal/character"
	"strings"
	"testing"
)

func TestAttributeCardLimits(t *testing.T) {
	for _, handler := range []string{"ITEM_useChangeStatus", "IuCS"} {
		s, v, use := cardFixture(t, handler)
		s.cfg.messages[1050], s.cfg.messages[1051] = "high", "low"
		s.cfg.messages[1054], s.cfg.messages[1053] = "vit+%d", "str-%d"
		a := &v.login.State
		a.Vital, a.Str, a.Tough, a.Quick, a.Magic = 200, 200, 100, 100, 200
		item := v.login.Items[8]
		for _, tc := range []struct{ text, message string }{
			{"3,-2,-1,0,0", "high"},
			{"0,0,-2,0,0", "low"},
		} {
			item.Text[3] = tc.text
			result, out := use(100)
			if result != handled || out != itemNotice(tc.message) || a.Vital != 200 || a.Str != 200 || a.Tough != 100 || v.login.Items[8] != item || item.Fields[9] != 2 {
				t.Fatal(handler, tc, out)
			}
		}
		item.Text[3] = "2,-2,0,0,0"
		result, out := use(101)
		if result != handled || a.Vital != 400 || a.Str != 0 || a.Tough != 100 || a.Quick != 100 || a.Magic != 200 ||
			v.login.Items[8] != nil || !strings.HasSuffix(out, itemNotice("vit+2")+itemNotice("str-2")) {
			t.Fatal(handler, "half of total", out)
		}
	}
}

func TestPetAttributeCardTarget(t *testing.T) {
	for _, handler := range []string{"ITEM_useChangePetStatus", "IuCP"} {
		s, v, use := cardFixture(t, handler)
		s.cfg.messages[2090], s.cfg.messages[2091] = "no pet", "pet %s"
		s.cfg.messages[1054], s.cfg.messages[1053] = "vit+%d", "str-%d"
		l := &v.login
		item := l.Items[8]
		item.Text[3] = "1,-1,0,0,0"
		pet := &character.Pet{Fields: [73]int32{0: 3, 8: 1, 11: 100, 12: 200, 13: 100, 14: 100, 15: 100, 42: 4}, Text: [5]string{0: "bird"}}
		for state := int32(0); state <= 1; state++ {
			if state == 1 {
				pet.Fields[70] = state
				if !s.world.EditAssets(v.presence, l, func(l *character.Login) bool {
					l.Pets = map[int]*character.Pet{3: pet}
					return true
				}) {
					t.Fatal("install pet")
				}
			}
			if result, out := use(100); result != handled || out != itemNotice("no pet") || l.Items[8] != item || pet.Fields[11] != 100 {
				t.Fatal(handler, state, out)
			}
		}
		l.State.Vital, l.State.HP = 300, 999
		pet.Fields[70] = 2
		result, out := use(101)
		if result != handled || !strings.HasPrefix(out, Numbers("sA", 3, 4)+"IsSy ") || !strings.Contains(out, itemNotice("pet bird")) ||
			pet.Fields[11] != 200 || pet.Fields[12] != 100 || l.State.Vital != 300 || l.State.HP != 999 || l.Items[8] != nil {
			t.Fatal(handler, result, out)
		}
	}
}

func TestImageCardLifetime(t *testing.T) {
	for _, handler := range []string{"ITEM_useChangeImage", "ITEM_useMetamorphosis", "IuCM"} {
		s, v, use := cardFixture(t, handler)
		s.cfg.messages[1354] = "form %s"
		l := &v.login
		l.State.OriginalImageNumber, l.State.BaseBaseImageNumber, l.State.BaseImageNumber = 100002, 100002, 100002
		item := l.Items[8]
		want := int32(0x18a24)
		transform := handler != "ITEM_useChangeImage"
		if transform {
			want = 123456
			item.Text[3] = "bad:bird"
			if result, out := use(100); result != handled || out != "" || item.Fields[9] != 2 || l.State.BaseImageNumber != 100002 {
				t.Fatal(handler, "bad image", result, out)
			}
			item.Text[3] = "123456:bird"
		}
		l.State.Penalty = 6
		if result, out := use(101); result != failed || out != "" || item.Fields[9] != 2 || l.State.BaseImageNumber != 100002 || l.State.BaseBaseImageNumber != 100002 {
			t.Fatal(handler, "rollback", result, out)
		}
		l.State.Penalty = 0
		result, out := use(102)
		inventory, record := strings.Index(out, "rU "), strings.Index(out, "nsY ")
		if result != handled || inventory < 0 || record < 0 || (inventory < record) != transform || item.Fields[9] != 1 ||
			l.State.BaseImageNumber != want || l.State.BaseBaseImageNumber != want || l.State.OriginalImageNumber != 100002 ||
			transform && !strings.HasSuffix(out, itemNotice("form bird")) {
			t.Fatal(handler, "change", result, out)
		}
		if err := l.Recalculate(s.cfg.data, nil); err != nil || l.State.BaseImageNumber != want {
			t.Fatal(handler, "recalculate", err)
		}
		if result, _ := use(103); result != handled || l.Items[8] != nil {
			t.Fatal(handler, "last item")
		}
		next := character.Login{State: l.State, Items: l.Items, Skills: []character.Skill{{ID: -1}}}
		if err := next.Restore(s.cfg.data, nil); err != nil || next.State.BaseImageNumber != 100002 || next.State.BaseBaseImageNumber != 100002 {
			t.Fatal(handler, "relogin", err)
		}
	}
}
