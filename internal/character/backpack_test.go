package character

import (
	"slices"
	"testing"
)

func TestPackBackpack(t *testing.T) {
	item := func(id, qty, dur int32) *Item { return &Item{Fields: [79]int32{0: id, 9: qty, 10: 5, 63: 1, 65: dur}} }
	a, b, c, d := item(42, 3, 1), item(42, 4, 1), item(42, 1, 2), item(42, 2, 1)
	x, y := item(11, 1, 1), item(10, 1, 1)
	x.Fields[63], y.Fields[63] = 0, 0
	stone, food, special, low := item(1, 1, 1), item(99, 1, 1), item(16001, 1, 1), item(3, 1, 1)
	stone.Text[1] = "魔石碎片"
	food.Fields[3] = 43
	bag := []*Item{x, nil, a, b, stone, y, c, food, nil, d, special, low}
	PackBackpack(bag)
	if !slices.Equal(bag, []*Item{food, special, low, a, b, c, stone, x, y, nil, nil, nil}) || a.Fields[9] != 5 || b.Fields[9] != 4 || c.Fields[9] != 1 {
		t.Fatal(bag)
	}
}
