CREATE TABLE IF NOT EXISTS `tbl_guild_dissolution` (
  `operationID` int NOT NULL AUTO_INCREMENT,
  `guildID` int NOT NULL,
  `globalID` int NOT NULL,
  `lastAccess` int NOT NULL,
  `reviewStatus` tinyint NOT NULL DEFAULT 0 COMMENT '0 pending, 1 matched, 2 conflict',
  PRIMARY KEY (`operationID`),
  KEY `idx_guild_status` (`guildID`,`reviewStatus`),
  KEY `idx_global_access` (`globalID`,`lastAccess`)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_unicode_ci;
