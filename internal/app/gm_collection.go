package app

import (
	"fmt"
	"github.com/dsc1025/cg-server/internal/resource"
	"strconv"
	"strings"
)

func (c *gmCall) recipe(id int32) *resource.Recipe {
	d := c.s.cfg.data
	if d == nil || d.Crafting == nil {
		return nil
	}
	i, ok := d.Crafting.RecipeIndex[id]
	if !ok || i < 0 || i >= len(d.Crafting.Recipes) {
		return nil
	}
	return &d.Crafting.Recipes[i]
}
func (c *gmCall) collectionFlag() string {
	a := &c.v.login.State
	args := strings.Fields(c.args)
	recipe := c.name == "setrecipeflg"
	all := c.name == "setallalbumflg"
	invalid := "invalid album ID or flag"
	if recipe {
		invalid = "invalid recipe or flag"
	}
	var id int32
	if !all {
		if len(args) != 2 {
			return c.fail(invalid)
		}
		n, ok := gmNumber(args[0])
		if !ok {
			return c.fail(invalid)
		}
		id = n
		args = args[1:]
	}
	if len(args) != 1 {
		return c.fail(invalid)
	}
	flag, err := strconv.ParseInt(args[0], 10, 32)
	if err != nil {
		return c.fail(invalid)
	}
	on := flag != 0
	label := "off"
	if on {
		label = "on"
	}
	if all {
		var value int32
		if on {
			value = -1
		}
		for i := range 30 {
			a.Album[i] = value
		}
		c.target += fmt.Sprintf(" album=1-960 flag=%t", on)
		return textPacket("Zd", "Album flags 1-960 "+label+".")
	}
	bit, words, kind := id-1, a.Album[:], "album"
	if recipe {
		if id >= 2048 || c.recipe(id) == nil {
			return c.fail(invalid)
		}
		bit, words, kind = id, a.Recipes[:], "recipe"
	} else if id < 1 || id > 1024 || c.name == "entryalbum" && id > 959 {
		return c.fail(invalid)
	}
	word := &words[bit/32]
	mask := int32(1) << (bit % 32)
	c.target += fmt.Sprintf(" %s=%d flag=%t->%t", kind, id, *word&mask != 0, on)
	if on {
		*word |= mask
	} else {
		*word &^= mask
	}
	if recipe {
		return textPacket("Zd", fmt.Sprintf("Recipe %d: %s.", id, label))
	}
	if c.name != "entryalbum" {
		return textPacket("Zd", "Album flag "+label+".")
	}
	name := ""
	if d := c.s.cfg.data; d != nil && d.Enemies != nil {
		for _, base := range d.Enemies.Bases {
			if base.Fields[32] == id {
				name = loginText(base.Name, 32)
				break
			}
		}
	}
	action := "cleared"
	if on {
		action = "registered"
	}
	return albumPacket(c.s.cfg.setup.Numbers["albumversion"], a.Album) + textPacket("Zd", fmt.Sprintf("Album %d %s %s. ok", id, name, action))
}
func (c *gmCall) collectionList() string {
	if c.args != "" {
		return c.fail("invalid arguments")
	}
	a := &c.v.login.State
	words, offset, limit, label := a.Recipes[:], 0, 2048, "Recipe"
	if c.name == "infoalbum" {
		words, offset, limit, label = a.Album[:], 1, 959, "Album"
	}
	var out, row strings.Builder
	count := 0
	for bit := 0; bit < limit; bit++ {
		if words[bit/32]&(1<<(bit%32)) == 0 {
			continue
		}
		fmt.Fprintf(&row, "%d ", bit+offset)
		count++
		if count%10 == 0 {
			out.WriteString(textPacket("Zd", row.String()))
			row.Reset()
		}
	}
	if row.Len() > 0 {
		out.WriteString(textPacket("Zd", row.String()))
	}
	out.WriteString(textPacket("Zd", fmt.Sprintf("%s IDs queued: %d. ok", label, count)))
	return out.String()
}
func (c *gmCall) recipeItems() string {
	id, ok := gmNumber(c.args)
	r := c.recipe(id)
	if !ok || r == nil || c.s.cfg.data.Items == nil {
		return c.fail("invalid recipe")
	}
	var out strings.Builder
	granted := 0
	for i := range 5 {
		material, required := r.Fields[4+i], r.Fields[9+i]
		if _, exists := c.s.cfg.data.Items.Index[material]; !exists || material < 0 || required <= 0 {
			continue
		}
		packet, n := c.grantItems(material, 1, false, required)
		if n == 0 {
			c.result = "material not granted"
			if granted > 0 {
				c.result = "partial material grant"
			}
			break
		}
		out.WriteString(packet)
		granted++
	}
	c.target += fmt.Sprintf(" recipe=%d material_stacks=%d", id, granted)
	out.WriteString(textPacket("Zd", fmt.Sprintf("Recipe %d: %d material stacks granted (%s).", id, granted, c.result)))
	return out.String()
}
