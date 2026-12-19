package game

import (
	"errors"
	"github.com/dsc1025/cg-server/internal/character"
	"github.com/dsc1025/cg-server/internal/resource"
	"os"
	"strconv"
	"strings"
)

type houseSign struct {
	room, deed int32
	contract   resource.HouseContract
	dir        string
	markers    [2]int32
	cells      [2]Cell
	active     int
}

func (w *World) markerCell(c Cell) *uint16 {
	if !w.Objects.contains(c) {
		return nil
	}
	m := w.Objects.data.FindMap(resource.Location{Group: int(c.Map), Floor: uint32(c.Floor)})
	if len(m.Objects) != m.Width*m.Height {
		return nil
	}
	return &m.Objects[int(c.Y)*m.Width+int(c.X)]
}

func (w *World) setNPCMarker(c Cell, image int32) bool {
	p := w.markerCell(c)
	if p == nil || image < 0 || image > 65535 {
		return false
	}
	*p = uint16(image)
	return true
}

func (w *World) houseSign(arg string, now uint32, dir string) *houseSign {
	var fields [12]int32
	for i, sep := range "|,,,||,,,|||" {
		value, rest, found := strings.Cut(arg, string(sep))
		if !found && i != 11 {
			return nil
		}
		v, err := strconv.ParseUint(value, 10, 31)
		if err != nil {
			return nil
		}
		fields[i], arg = int32(v), rest
	}
	if arg != "" {
		return nil
	}
	if dir == "" {
		dir = "house"
	}
	sign := houseSign{room: fields[10], deed: fields[11], dir: dir}
	for i := range sign.cells {
		f := fields[i*5:]
		sign.cells[i] = Cell{f[1], f[2], f[3], f[4]}
		sign.markers[i] = f[0]
		if f[0] < 100000 && (f[0] > 65535 || w.markerCell(sign.cells[i]) == nil) {
			return nil
		}
	}
	c := sign.cells[1]
	contract, err := resource.LoadContract(sign.dir, int(c.Floor), int(c.X), int(c.Y))
	if err != nil && !errors.Is(err, os.ErrNotExist) {
		return nil
	}
	sign.contract = contract
	if err == nil && int64(contract.Expires) > int64(now) {
		sign.active = 1
	}
	return &sign
}

func (w *World) placeSign(n *NPC, sign *houseSign) bool {
	if !w.Objects.Move(n.Object, sign.cells[sign.active]) {
		return false
	}
	w.applySign(n, sign)
	return true
}

func (w *World) applySign(n *NPC, sign *houseSign) {
	i := sign.active
	c := sign.cells[i]
	s := &n.State
	s.MapID, s.Floor, s.X, s.Y = c.Map, c.Floor, c.X, c.Y
	if sign.markers[1-i] < 100000 {
		w.setNPCMarker(sign.cells[1-i], 0)
	}
	image := sign.markers[i]
	if image < 100000 {
		w.setNPCMarker(c, image)
		image = 0
	}
	s.BaseImageNumber, s.BaseBaseImageNumber = image, image
	n.house = sign
}

func (w *World) stockShop(n *NPC, factory NPCFactory, now int32) bool {
	data := w.Objects.data
	if data.Items == nil || factory.Roll == nil {
		return false
	}
	limit := 28 + 20*int(min(4, max(0, factory.Config.Integer("extbagpage", 0))))
	for _, id := range n.Definition.ShopProducts(limit) {
		if _, ok := data.Items.Index[id]; !ok {
			break
		}
		item := character.NewItem(id, now, data, factory.Config, factory.Roll)
		if item == nil {
			return false
		}
		item.Fields[9], item.Fields[63] = 1, 1
		h, ok := w.items.Acquire(OwnedItem{Item: item, Slot: len(n.Stock)})
		if !ok {
			return false
		}
		n.Stock = append(n.Stock, h)
	}
	return true
}
