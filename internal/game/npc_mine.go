package game

import (
	"fmt"
	"github.com/dsc1025/cg-server/internal/resource"
)

func (w *World) RemoveMineWarp(dest Cell) (NPCChange, bool) {
	for _, slot := range w.npcs.entries {
		n := slot.value
		if n == nil || n.State.WhichType != 7 || n.State.Floor != dest.Floor || n.State.X != dest.X || n.State.Y != dest.Y {
			continue
		}
		dest.Map = n.State.MapID
		return NPCChange{Object: n.Object, Cell: dest, Remove: true}, w.ReleaseNPC(n.Object)
	}
	return NPCChange{}, false
}

type MineMaster struct {
	Name, Owner string
	Mode        int32
	polling     bool
	positions   [3]Cell
	messages    map[int32]string
}

func newMineMaster(d *resource.NPC, messages map[int32]string) *MineMaster {
	m := &MineMaster{messages: messages}
	for i := range m.positions {
		var fields [4]int32
		count := d.ArgumentGroup(i, fields[:])
		if i == 0 {
			m.polling = count == 4
		}
		m.positions[i] = Cell{fields[0], fields[1], fields[2], fields[3]}
	}
	var mode [1]int32
	d.ArgumentGroup(3, mode[:])
	if uint32(mode[0]) <= 2 {
		m.Mode = mode[0]
	}
	return m
}

func (w *World) relocateMineNPC(n *NPC, to Cell, region bool, notify func(NPCChange)) {
	s := &n.State
	from := Cell{s.MapID, s.Floor, s.X, s.Y}
	notify(NPCChange{Object: n.Object, Cell: from, Remove: true})
	if w.Objects.Move(n.Object, to) {
		s.MapID, s.Floor, s.X, s.Y = to.Map, to.Floor, to.X, to.Y
		if region {
			notify(NPCChange{Object: n.Object, Cell: from, Region: true})
			notify(NPCChange{Object: n.Object, Cell: to, Region: true})
		}
	} else {
		to = from
	}
	notify(NPCChange{Object: n.Object, Cell: to, Show: true})
}

func (w *World) tickMine(n *NPC, now uint32, notify func(NPCChange)) {
	m := n.Mine
	if m == nil || !m.polling || now-n.Origins[0] < 10 {
		return
	}
	n.Origins[0] = now
	for _, h := range w.Objects.At(m.positions[1]) {
		item := w.Objects.Appearance(h).Item
		if item == nil || item.Fields[0] != 19111 {
			continue
		}
		m.polling = false
		s := &n.State
		if s.MapID != 1 {
			return
		}
		to := m.positions[2]
		for _, other := range w.Objects.At(Cell{s.MapID, s.Floor, s.X, s.Y}) {
			if warp := w.NPC(other); warp != nil && warp.State.WhichType == 7 {
				w.relocateMineNPC(warp, to, true, notify)
				break
			}
		}
		m.Owner = resource.NPC{Name: item.Text[2]}.DisplayName()
		if m.messages != nil {
			label := [3]int32{848, 849, 850}[m.Mode]
			m.Name = resource.NPC{Name: fmt.Sprintf(m.messages[846], m.Owner, m.messages[label])}.DisplayName()
			if floor := w.Objects.data.FindMap(resource.Location{Group: 1, Floor: uint32(m.positions[0].Floor)}); floor != nil {
				floor.Name = m.Name
			}
		}
		to.X--
		to.Y--
		w.relocateMineNPC(n, to, false, notify)
		return
	}
}
