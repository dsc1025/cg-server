package character

import (
	"fmt"
	"github.com/dsc1025/cg-server/internal/config"
	"github.com/dsc1025/cg-server/internal/resource"
	"math"
	"strings"
)

func NewItem(id, now int32, d *resource.Data, cfg config.Primary, roll resource.Random) *Item {
	if d == nil || d.Items == nil || roll == nil {
		return nil
	}
	i, ok := d.Items.Index[id]
	if !ok || i < 0 || i >= len(d.Items.Templates) {
		return nil
	}
	t := &d.Items.Templates[i]
	f, ok := t.Roll(roll)
	if !ok {
		return nil
	}
	check := roll(1, 100)
	if check < 1 || check > 100 {
		return nil
	}
	f[63], f[67] = 0, now
	if int32(check) <= f[59] {
		f[63] = 1
	}
	if d.Crafting != nil && d.Crafting.Minutes(f[0]) > 0 {
		f[68] = 2
	} else {
		f[68], f[69] = 0, 0
	}
	if f[10] < 1 {
		f[9], f[10] = 1, 1
	} else {
		f[9] = min(f[9], f[10])
	}
	f[65] = f[13]
	item := &Item{Fields: f, Text: t.Text}
	switch t.Text[5] {
	case "ITEM_initMasterKey", "IiMK":
		item.Fields[70] = 16
	case "ITEM_initStampItem", "IiSI":
		if f[72] != 1 {
			item.Fields[70], item.Fields[71], item.Fields[72] = 0, 0, 1
		}
	case "ITEM_initSacrifice", "IiSc":
		if f[70] <= 0 {
			lo, hi := 1, 1
			if n, _ := fmt.Sscanf(t.Text[3], "%d,%d", &lo, &hi); n == 2 {
				lo = roll(min(lo, hi), hi)
			}
			item.Fields[70] = int32(lo)
		}
	case "ITEM_initLotteryGold", "IiLG":
		return item.ticket(cfg, roll, "lotterygoldrate", "20000,2600,1200,600,16,2", 6)
	case "ITEM_initLotteryPet", "IiLP":
		return item.ticket(cfg, roll, "lotterypetrate", "4800,2400,64,8", 4)
	case "ITEM_initLotteryItem", "IiLI":
		return item.ticket(cfg, roll, "lotteryitemrate", "20000,2600,640,64,16,2", 6)
	}
	return item
}

func (item *Item) ticket(cfg config.Primary, roll resource.Random, key, fallback string, symbols int) *Item {
	r := roll(0, 99999)
	if r < 0 || r > 99999 {
		return nil
	}
	if item.Fields[72] == 1 {
		return item
	}
	text := fallback
	if cfg != nil {
		text = cfg.Text(key, fallback, 4096)
	}
	commas := strings.Count(text, ",")
	prize := 6
	var threshold, weight int32
	for i := range symbols {
		if i <= commas {
			part, rest, _ := strings.Cut(strings.TrimLeft(text, ","), ",")
			if part == "" {
				return nil
			}
			text = rest
			var value int64
			fmt.Sscanf(part, "%d", &value)
			weight = int32(max(math.MinInt32, min(math.MaxInt32, value)))
		}
		threshold += weight
		if int32(r) < threshold {
			prize = symbols - 1 - i
			break
		}
	}
	var values [6]byte
	var counts [6]int
	position, maximum := 0, 5
	if prize != 6 {
		position, maximum, counts[prize] = 3, 4, 3
		for i := range 3 {
			values[i] = byte(prize + 1)
		}
	}
	first := position
	for position < 6 {
		n := roll(0, symbols-1)
		if n < 0 || n >= symbols {
			return nil
		}
		if counts[n] >= 2 {
			continue
		}
		if position == first {
			pair := roll(0, 2)
			if pair < 0 || pair > 2 {
				return nil
			}
			if pair > 0 {
				values[position] = byte(n + 1)
				position++
				counts[n]++
			}
		}
		values[position] = byte(n + 1)
		position++
		counts[n]++
	}
	if prize != 6 {
		values[0], values[5] = values[5], values[0]
	}
	for range 10 {
		a, b := roll(0, maximum), roll(0, maximum)
		if a < 0 || b < 0 || a > maximum || b > maximum {
			return nil
		}
		values[a], values[b] = values[b], values[a]
	}
	item.Text[0], item.Text[3] = "", string(values[:])
	item.Fields[70], item.Fields[71], item.Fields[72] = int32(prize), 0, 1
	return item
}
