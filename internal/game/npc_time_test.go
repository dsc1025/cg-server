package game

import (
	"github.com/dsc1025/cg-server/internal/resource"
	"testing"
	"time"
)

func TestNPCClock(t *testing.T) {
	const epoch = 0x100000000 - 0xc517fa19
	for _, test := range [][2]uint32{{1199, 8}, {1200, 1}, {2099, 1}, {2100, 2}, {4799, 2}, {4800, 4}, {5699, 4}, {5700, 8}} {
		for _, mask := range []uint32{1, 2, 4, 8} {
			if npcEnabled(int32(mask), epoch+test[0]) != (mask == test[1]) {
				t.Fatal(test, mask)
			}
		}
	}
	d := resource.NPC{Type: 8, Fields: [22]int32{6: 1, 18: 100, 20: 1, 21: 1}}
	w := npcWorld(t, 1, 1, 1, d)
	w.SpawnNPCs(time.Unix(epoch, 0), false, NPCFactory{})
	h, _ := w.Objects.ByNumber(0)
	n := w.NPC(h)
	if n == nil || n.Enabled || n.State.BaseImageNumber != 0 {
		t.Fatal("hidden")
	}
	var changes []NPCChange
	notify := func(c NPCChange) { changes = append(changes, c) }
	w.TickNPCs(epoch+1200, notify)
	w.TickNPCs(epoch+1201, notify)
	if len(changes) != 1 || !changes[0].Show || n.State.BaseImageNumber != 100 {
		t.Fatal(changes)
	}
	w.TickNPCs(epoch+2100, notify)
	if len(changes) != 2 || !changes[1].Remove || n.Enabled {
		t.Fatal(changes)
	}
	w.Objects.data.NPCs = nil
	w.TickNPCs(epoch+2101, notify)
	w.TickNPCs(epoch+2102, notify)
	if len(changes) != 3 || w.NPC(h) != nil || w.Usage().Objects.Used != 0 {
		t.Fatal(changes)
	}
}

func TestNPCRecovery(t *testing.T) {
	d := resource.NPC{Type: 9, Argument: "1", Fields: [22]int32{6: 1, 18: 100, 20: 1}}
	w := npcWorld(t, 1, 1, 1, d)
	w.SpawnNPCs(time.Unix(100, 0), false, NPCFactory{})
	h, _ := w.Objects.ByNumber(0)
	if c, ok := w.HideNPC(h, 100, 1, 1); !ok || !c.Region || !c.Remove || w.Objects.Appearance(h).Event != 5 {
		t.Fatal(c)
	}
	count := 0
	notify := func(c NPCChange) {
		count++
		if !c.Region || !c.Show || w.Objects.Appearance(h).Event != 2 || w.NPC(h).State.BaseImageNumber != 100 {
			t.Fatal(c)
		}
	}
	w.TickNPCs(159, notify)
	if count != 0 {
		t.Fatal("early")
	}
	w.TickNPCs(160, notify)
	w.TickNPCs(161, notify)
	w.HideNPC(h, 162, 1, 1)
	w.ReleaseNPC(h)
	w.SpawnNPCs(time.Unix(163, 0), false, NPCFactory{})
	w.TickNPCs(222, notify)
	if _, ok := w.HideNPC(h, 223, 1, 1); ok || count != 1 {
		t.Fatal("stale recovery")
	}
}

func TestNPCWarpExpiry(t *testing.T) {
	d := resource.NPC{Argument: "0|1|1|1|0|0|0|0|0|0|0|0|120", Fields: [22]int32{6: 1, 20: 1}}
	w := npcWorld(t, 1, 1, 1, d)
	w.SpawnNPCs(time.Unix(100, 0), false, NPCFactory{})
	count := 0
	notify := func(c NPCChange) {
		count++
		if !c.Remove || !c.Region {
			t.Fatal(c)
		}
	}
	w.TickNPCs(159, notify)
	if count != 0 {
		t.Fatal("early expiry")
	}
	w.TickNPCs(160, notify)
	if count != 1 || w.SpawnNPCs(time.Unix(161, 0), true, NPCFactory{}) != 0 {
		t.Fatal("expired warp")
	}
}
