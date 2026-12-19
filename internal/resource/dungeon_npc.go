package resource

import (
	"fmt"
	"strings"

	"github.com/dsc1025/cg-server/internal/random"
)

func (n NPC) dungeonClone(m *Map, x, y, dir int32) (NPC, bool) {
	if m == nil || m.ID == 0 || x < 0 || y < 0 || int(x) >= m.Width || int(y) >= m.Height || dir < 0 || dir > 7 {
		return NPC{}, false
	}
	f := &n.Fields
	f[0], f[1], f[2], f[3], f[4], f[5], f[6] = 1, m.DungeonID, m.Sequence, 1, 1, 1, int32(m.ID)
	for i := 7; i <= 14; i += 2 {
		f[i], f[i+1] = x, y
	}
	f[17], f[19], f[20], f[21] = dir, 0, 1, 0
	switch n.FixedKind() {
	case 7, 29, 40, 41, 42, 44:
		return n, true
	}
	return NPC{}, false
}

func (d *Data) dungeonSource(id int32) (NPC, bool) {
	for _, n := range d.NPCs {
		if n.Type >= 0 && n.Fields[0] != 1 && n.Fields[1] == id {
			return n, true
		}
	}
	return NPC{}, false
}

func (d *Data) dungeonPilot(c *DungeonConfig, f *GeneratedFloor, mt *random.MT) (int32, bool) {
	src, ok := d.dungeonSource(770012)
	if !ok || d.Items == nil {
		return -1, false
	}
	xy := f.Special[0]
	n, ok := src.dungeonClone(f.Map, int32(xy[0]), int32(xy[1]), 0)
	if !ok {
		return -1, false
	}
	r := func(a, b int) int { return int(mt.Between(int32(a), int32(b))) }
	boss, ok := d.Travel.SelectBoss(c.Fields[97], r)
	if !ok {
		return -1, false
	}
	item := boss.Fields[6]
	if item < 1 {
		var choices []int32
		for i := range d.Items.Templates {
			it := &d.Items.Templates[i]
			if it.Fields[3] == 46 {
				choices = append(choices, it.Fields[0])
			}
		}
		item = 19010
		if len(choices) > 0 {
			item = choices[r(0, len(choices)-1)]
		}
	}
	n.Fields[17], n.Fields[18] = mt.Between(0, 7), boss.Fields[1]
	n.Name, n.Argument = boss.Name, boss.Argument(item)
	f.npcs = append(f.npcs, n)
	return item, true
}

func (d *Data) ordinaryNPCs(c *DungeonConfig, f *GeneratedFloor, mt *random.MT) {
	for i := 1; i < len(f.Special); i++ {
		xy := f.Special[i]
		if xy[0] < 0 {
			continue
		}
		dir := mt.Between(0, 7)
		src, ok := d.dungeonSource(c.Fields[98+2*(i-1)])
		if !ok {
			continue
		}
		if n, ok := src.dungeonClone(f.Map, int32(xy[0]), int32(xy[1]), dir); ok {
			f.npcs = append(f.npcs, n)
		}
	}
}

func (d *Data) fixedNPC(c *DungeonConfig, m *Map, boss bool, exit Point, template Point) (NPC, bool) {
	id, x := int32(770011), int32(5)
	if boss {
		id, x = c.Fields[94], 9
	}
	src, ok := d.dungeonSource(id)
	if !ok {
		return NPC{}, false
	}
	n, ok := src.dungeonClone(m, x, 5, src.Fields[17])
	if !ok {
		return NPC{}, false
	}
	if !boss {
		if c.Fields[11] != 0 {
			exit = Point{Location{0, uint32(c.Fields[11])}, int(c.Fields[13]), int(c.Fields[14])}
		}
		n.Argument = fmt.Sprintf("%d|0,%d,%d,%d|%d|", min(c.Fields[48]/10+1, 10), exit.Floor, exit.X, exit.Y, c.Fields[114])
		return n, true
	}
	flag := int32(0)
	if int32(template.Floor) > 0 {
		flag = c.Fields[114]
	}
	n.Argument += strings.Repeat("|", max(0, 18-strings.Count(n.Argument, "|")))
	n.Argument += fmt.Sprintf("%d,%d,%d,%d|1|%d|%d,%d|%d|", exit.Group, exit.Floor, exit.X, exit.Y, int32(template.Floor), template.X, template.Y, flag)
	return n, len(n.Argument) < 512
}

func (n NPC) dungeonRow() string {
	return n.TypeName() + "\t" + n.Name + "\t" + dungeonColumns(n.Fields[:]) + n.Argument
}
