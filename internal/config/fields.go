package config

// Field sizes and path flags follow setup_config.c.
func setupField(key string) (capacity, width int, joined bool) {
	switch key {
	case "debuglevel":
		return 0, 1, false
	case "usememoryunit":
		return 0, 4, false
	case "usememoryunitnum":
		return 0, 4, false
	case "acserv":
		return 32, 0, false
	case "acservport":
		return 0, 2, false
	case "mlserv":
		return 32, 0, false
	case "mlservport":
		return 0, 2, false
	case "acpasswd":
		return 32, 0, false
	case "gameservname":
		return 32, 0, false
	case "port":
		return 0, 2, false
	case "servernumber":
		return 0, 4, false
	case "adjusttime":
		return 0, 4, false
	case "shipadjust":
		return 0, 4, false
	case "reuseaddr":
		return 0, 4, false
	case "nodelay":
		return 0, 4, false
	case "saacwritenum":
		return 0, 4, false
	case "saacreadnum":
		return 0, 4, false
	case "fdnum":
		return 0, 2, false
	case "dummynum":
		return 0, 2, false
	case "petnum":
		return 0, 4, false
	case "othercharnum":
		return 0, 4, false
	case "dbservname":
		return 32, 0, false
	case "dbusername":
		return 32, 0, false
	case "dbpassword":
		return 32, 0, false
	case "dbdatabasename":
		return 32, 0, false
	case "dbcharset":
		return 32, 0, false
	case "dbport":
		return 0, 4, false
	case "dbengine":
		return 0, 4, false
	case "dbquenum":
		return 0, 4, false
	case "authquenum":
		return 0, 4, false
	case "objnum":
		return 0, 4, false
	case "itemnum":
		return 0, 4, false
	case "battlenum":
		return 0, 4, false
	case "autodungeonnum":
		return 0, 4, false
	case "housenum":
		return 0, 4, false
	case "mapjobnum":
		return 0, 4, false
	case "boltaclistnum":
		return 0, 4, false
	case "boltacnum":
		return 0, 4, false
	case "itemboxentrynum":
		return 0, 4, false
	case "topdir":
		return 64, 0, false
	case "mapdir":
		return 64, 0, true
	case "materialmapdir":
		return 64, 0, true
	case "autodungeonmapdir":
		return 64, 0, false
	case "housemapdir":
		return 64, 0, false
	case "houseroomfile":
		return 64, 0, false
	case "tech_areafile":
		return 64, 0, false
	case "maptilefile":
		return 64, 0, true
	case "battlemapfile":
		return 64, 0, true
	case "maplogfile":
		return 64, 0, false
	case "itemfile":
		return 64, 0, true
	case "itemrecipefile":
		return 64, 0, true
	case "itemmaterialfile":
		return 64, 0, true
	case "titlenamefile":
		return 64, 0, true
	case "titleconfigfile":
		return 64, 0, false
	case "encountfile":
		return 64, 0, false
	case "enemyfile":
		return 64, 0, false
	case "enemybasefile":
		return 64, 0, false
	case "groupfile":
		return 64, 0, false
	case "magicfile":
		return 64, 0, false
	case "itematomfile":
		return 64, 0, false
	case "effectfile":
		return 64, 0, true
	case "quizfile":
		return 64, 0, true
	case "jobsfile":
		return 64, 0, true
	case "jobs_ancestryfile":
		return 64, 0, true
	case "skillfile":
		return 64, 0, true
	case "skillexpfile":
		return 64, 0, true
	case "skilllvfile":
		return 64, 0, true
	case "techfile":
		return 64, 0, true
	case "techareafile":
		return 64, 0, true
	case "rebirthfile":
		return 64, 0, false
	case "battlerebirthfile":
		return 64, 0, false
	case "ridepetfile":
		return 64, 0, false
	case "debuggerfile":
		return 64, 0, true
	case "maketimefile":
		return 64, 0, true
	case "msgtxtfile":
		return 64, 0, false
	case "badmsgtxtfile":
		return 64, 0, false
	case "itemautofile":
		return 64, 0, false
	case "shipfile":
		return 64, 0, true
	case "harborfile":
		return 64, 0, true
	case "morphfile":
		return 64, 0, true
	case "morphpuk2file":
		return 64, 0, false
	case "kiribanfile":
		return 64, 0, true
	case "guisefile":
		return 64, 0, true
	case "rssfile":
		return 64, 0, true
	case "fishfile":
		return 64, 0, true
	case "lsgenlogfilename":
		return 64, 0, true
	case "storedir":
		return 64, 0, true
	case "npcfile":
		return 64, 0, false
	case "warpfile":
		return 64, 0, false
	case "borderfile":
		return 64, 0, false
	case "dungeonconffile":
		return 64, 0, false
	case "dungeonnpcfile":
		return 64, 0, false
	case "dungeonencountfile":
		return 64, 0, false
	case "makeseqfile":
		return 64, 0, false
	case "activedungeonfile":
		return 64, 0, false
	case "itemboxfile":
		return 64, 0, false
	case "tobossnpcfile":
		return 64, 0, false
	case "petmailimpossiblefile":
		return 64, 0, true
	case "petmailmistakefile":
		return 64, 0, true
	case "enemyaifile":
		return 64, 0, true
	case "enemymsgfile":
		return 64, 0, true
	case "logdir":
		return 64, 0, false
	case "logconfname":
		return 64, 0, false
	case "mapjobfile":
		return 64, 0, false
	case "chatmagicpasswd":
		return 64, 0, false
	case "chatmagiccdkeycheck":
		return 0, 4, false
	case "filesearchnum":
		return 0, 4, false
	case "npccreatenum":
		return 0, 4, false
	case "encountmemorynum":
		return 0, 4, false
	case "techareamemorynum":
		return 0, 4, false
	case "netiointerval":
		return 0, 4, false
	case "walkinterval":
		return 0, 4, false
	case "cainterval":
		return 0, 4, false
	case "cdinterval":
		return 0, 4, false
	case "charsaveinterval":
		return 0, 4, false
	case "onelooptime":
		return 0, 4, false
	case "petdeletetime":
		return 0, 4, false
	case "itemdeletetime":
		return 0, 4, false
	case "getskillpopulationtime":
		return 0, 4, false
	case "addressbookoffmesgnum":
		return 0, 4, false
	case "protocolreadfrequency":
		return 0, 4, false
	case "allowerrornum":
		return 0, 4, false
	case "loghour":
		return 0, 4, false
	case "battledebugmsg":
		return 0, 4, false
	case "nologinrankdown":
		return 0, 4, false
	case "endofgmsvfile":
		return 64, 0, false
	case "albumversion":
		return 0, 4, false
	case "fctime":
		return 0, 4, false
	case "fccount":
		return 0, 4, false
	case "fcwait":
		return 0, 4, false
	case "unfairuserdown":
		return 0, 4, false
	case "isaocheck":
		return 0, 4, false
	case "isaotrialcheck":
		return 0, 4, false
	case "golddeletetime":
		return 0, 4, false
	case "checksyslogfile":
		return 64, 0, false
	case "extraipaddress":
		return 22, 0, false
	case "timeoutsafetime":
		return 0, 4, false
	case "timeoutchecktime":
		return 0, 4, false
	case "housecontractserver":
		return 0, 4, false
	case "macrouserdown":
		return 0, 4, false
	case "mouselist":
		return 0, 4, false
	case "mousecount":
		return 0, 4, false
	case "housetime":
		return 0, 4, false
	case "nocompress":
		return 0, 4, false
	case "betaserver":
		return 0, 4, false
	case "geneboxratefile":
		return 64, 0, false
	case "guildnum":
		return 0, 4, false
	case "guildsaveinterval":
		return 0, 4, false
	case "guildlogfile":
		return 64, 0, false
	case "guildmonsterfile":
		return 64, 0, false
	case "guildmonsterrankfile":
		return 64, 0, false
	case "guildmonsteritemfile":
		return 64, 0, false
	case "guildmonsterfavoritefile":
		return 64, 0, false
	case "guildmonstertextfile":
		return 64, 0, false
	case "guildmonsterlogfile":
		return 64, 0, false
	case "breedingroomsaveinterval":
		return 0, 4, false
	case "daychargetouse":
		return 0, 4, false
	case "paymoneytoonce":
		return 0, 4, false
	case "beforemoney":
		return 0, 4, false
	case "beforehandgivemoney":
		return 0, 4, false
	case "guilditemboxsaveinterval":
		return 0, 4, false
	case "profilelist":
		return 64, 0, false
	case "aboutlist":
		return 64, 0, false
	case "profileversion":
		return 0, 4, false
	case "aboutversion":
		return 0, 4, false
	case "mailcharge":
		return 0, 4, false
	case "version_conf":
		return 64, 0, false
	case "register_enable":
		return 32, 0, false
	case "register_interval":
		return 32, 0, false
	case "register_limit":
		return 32, 0, false
	case "register_trial":
		return 32, 0, false
	}
	return 0, 0, false
}
