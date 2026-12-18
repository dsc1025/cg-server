package character

import "github.com/dsc1025/cg-server/internal/resource"

func (i *Item) Category() int32 {
	switch i.Fields[3] {
	case 0, 1, 2, 3, 4, 5, 6, 7:
		return 2
	case 8, 9:
		return 0
	case 10, 11, 12:
		return 1
	case 13, 14:
		return 4
	case 15, 16, 17, 18, 19, 20, 21, 55:
		return 5
	case 22:
		return 7
	}
	return -1
}
func (i *Item) Usable(l *Login, pet *Pet, d *resource.Skills) bool {
	f := &i.Fields
	if f[63] == 0 {
		return false
	}
	required := int32(0)
	if f[11] == 1 {
		required = 1
	} else if f[11] > 1 {
		required = (f[11] - 1) * 10
	}
	if pet != nil {
		return f[3] >= 56 && f[3] <= 61 && pet.Fields[8] >= required
	}
	if i.Category() < 0 || l.Status.LevelLimit < required {
		return false
	}
	if f[45] == 10 && (l.State.JobAncestry == 0 || l.State.JobAncestry != f[46] && l.State.JobAncestry != f[47]) {
		return false
	}
	index, ok := d.JobIndex[l.State.MainJob]
	if !ok {
		return true
	}
	kind := f[3]
	if kind == 55 {
		kind = 17
	}
	return d.Jobs[index].Fields[9+kind] >= f[11]
}
func (i *Item) DisplayFlags(key string, usable bool) int32 {
	f := &i.Fields
	flags := (f[4] & 11) << 8
	if f[54] != 0 {
		flags |= 1
	}
	if f[3] == 23 {
		flags |= 4
	}
	if f[63] != 0 {
		flags |= 8
	}
	if i.Enabled {
		flags |= 16
	}
	if f[53] != 0 {
		flags |= 32
	}
	if f[52] != 0 {
		flags |= 64
	}
	if usable {
		flags |= 128
	}
	if i.Text[4] == key {
		flags |= 1024
	}
	if f[64] != 0 {
		flags |= 4096
	}
	return flags
}
func (i *Item) DisplayImage() int32 {
	images := [...]int32{0x4e4b, 0x4ee8, 0x4fd8, 0x5079, 0x5149, 0x520b, 0x52d0, 0x61a8, 0x5399, 0x53c2, 0x546a, 0x549b, 0x54c4, 0x5528, 0x5553, 0x64c9, -1, 0x6401, 0x6281}
	k := i.Fields[3]
	if i.Fields[63] == 0 && k >= 0 && int(k) < len(images) && images[k] != -1 {
		return images[k]
	}
	return i.Fields[1]
}
func (i *Item) StartTimer(c *resource.Crafting, now int32) {
	if i.Fields[68] == 2 {
		i.Fields[68], i.Fields[69] = 1, now+c.Minutes(i.Fields[0])*60
	}
}
