/* The languages the port offers: those TreeFrogUI has a pack for, less Arabic,
 * which needs right-to-left and joined letters that the text here cannot do.
 * In ZG_... order (engine.h). All but English and Japanese are drafts that no
 * native speaker has looked over yet.
 *
 * `code` is TreeFrogUI's name for the language; a translation of the game's
 * messages is looked for as <lang_dir>/<scene folder>.<file>.txt. Japanese is
 * the game's own text. The port's own words are here, and those of the game's
 * title and pause menus. In English those two menus are the game's pictures; in
 * the others the port draws these words after them (the title's from the same
 * list of words as the pause menu's, so each language's must suit both). The
 * signs name the title's "continue" word: change them together.
 * tools/bakemenu.py must be run again for characters it has not drawn yet.
 *
 * tools/bakefont.py takes the characters for the font from this file; those
 * between the "Chinese forms" marks are baked again in their Chinese shapes. */
#ifndef LANGUAGES_H
#define LANGUAGES_H

#include <stddef.h>

enum {
	W_OPTIONS, W_LANGUAGE, W_MUSIC, W_BACK, W_HELP_OPTIONS,
	W_USER_STAGE, W_DEMO, W_REIMAGINED, W_MIRRORED,
	W_CONTINUE_REIMAGINED, W_CONTINUE_MIRRORED, W_HELP_CHOOSER,
	/* the game's title menu (with W_USER_STAGE and W_OPTIONS) and pause menu */
	W_START, W_CONTINUE, W_QUIT, W_PAUSE, W_RESUME, W_TITLE,
	W_COUNT
};

typedef struct {
	const char *code;       /* as written in system.ini */
	const char *file;       /* NULL: the game's own Japanese */
	const char *name;       /* what the language calls itself */
	const char *words[W_COUNT];
} ZgLanguage;

static const ZgLanguage zg_languages[ZG_LANGUAGES] = {
	[ZG_ENGLISH] = { "en_US", "en", "English", {
		"Options", "Language", "Music", "Back", "Left/Right change    B OK    A back",
		"User Stage", "Demo Stage", "Stage 1 Reimagined", "Stage 1 Mirrored",
		"Continue Reimagined", "Continue Mirrored", "B OK    A back",
		"Start", "Continue", "Quit", "Pause", "Resume", "Title" } },
	[ZG_JAPANESE] = { "ja_JP", NULL, "日本語", {
		"オプション", "言語", "音楽", "戻る", "←→ 変更   B 決定   A 戻る",
		"ユーザーステージ", "デモステージ", "ステージ1 再構築版", "ステージ1 左右反転版",
		"再構築版のつづきから", "反転版のつづきから", "B 決定   A 戻る",
		"スタート", "つづきから", "終了", "ポーズ", "再開", "タイトルへ" } },
	[ZG_GERMAN] = { "de_DE", "de", "Deutsch", {
		"Optionen", "Sprache", "Musik", "Zurück", "Links/Rechts: ändern    B: OK    A: zurück",
		"Eigene Level", "Demo-Level", "Level 1: neu erdacht", "Level 1: gespiegelt",
		"Weiter: neu erdacht", "Weiter: gespiegelt", "B: OK    A: zurück",
		"Start", "Weiter", "Beenden", "Pause", "Fortsetzen", "Titelmenü" } },
	[ZG_SPANISH] = { "es_ES", "es", "Español", {
		"Opciones", "Idioma", "Música", "Volver", "Izq./Der.: cambiar    B: aceptar    A: volver",
		"Fases de usuario", "Fase de demostración", "Fase 1 reimaginada", "Fase 1 en espejo",
		"Continuar: reimaginada", "Continuar: en espejo", "B: aceptar    A: volver",
		"Empezar", "Continuar", "Salir", "Pausa", "Reanudar", "Título" } },
	[ZG_FRENCH] = { "fr_FR", "fr", "Français", {
		"Options", "Langue", "Musique", "Retour", "Gauche/Droite : changer    B : OK    A : retour",
		"Niveaux utilisateur", "Niveau de démo", "Niveau 1 réinventé", "Niveau 1 en miroir",
		"Continuer : réinventé", "Continuer : miroir", "B : OK    A : retour",
		"Commencer", "Continuer", "Quitter", "Pause", "Reprendre", "Titre" } },
	[ZG_ITALIAN] = { "it_IT", "it", "Italiano", {
		"Opzioni", "Lingua", "Musica", "Indietro", "Sinistra/Destra: cambia    B: OK    A: indietro",
		"Livelli utente", "Livello dimostrativo", "Livello 1 reinventato", "Livello 1 a specchio",
		"Continua: reinventato", "Continua: a specchio", "B: OK    A: indietro",
		"Inizia", "Continua", "Esci", "Pausa", "Riprendi", "Titolo" } },
	[ZG_POLISH] = { "pl_PL", "pl", "Polski", {
		"Opcje", "Język", "Muzyka", "Wstecz", "Lewo/Prawo: zmiana    B: OK    A: wstecz",
		"Etapy użytkownika", "Etap pokazowy", "Etap 1 na nowo", "Etap 1 w lustrze",
		"Kontynuuj: na nowo", "Kontynuuj: lustro", "B: OK    A: wstecz",
		"Start", "Kontynuuj", "Wyjście", "Pauza", "Wznów", "Menu główne" } },
	[ZG_PORTUGUESE] = { "pt_BR", "pt_BR", "Português (BR)", {
		"Opções", "Idioma", "Música", "Voltar", "Esquerda/Direita: mudar    B: OK    A: voltar",
		"Fases do usuário", "Fase de demonstração", "Fase 1 reimaginada", "Fase 1 espelhada",
		"Continuar: reimaginada", "Continuar: espelhada", "B: OK    A: voltar",
		"Iniciar", "Continuar", "Sair", "Pausa", "Retomar", "Título" } },
	[ZG_RUSSIAN] = { "ru_RU", "ru", "Русский", {
		"Настройки", "Язык", "Музыка", "Назад", "Влево/Вправо: изменить    B: OK    A: назад",
		"Свои уровни", "Демо-уровень", "Уровень 1: по-новому", "Уровень 1: зеркальный",
		"Продолжить: по-новому", "Продолжить: зеркальный", "B: OK    A: назад",
		"Начать", "Продолжить", "Выход", "Пауза", "Вернуться", "Главное меню" } },
	[ZG_TURKISH] = { "tr_TR", "tr", "Türkçe", {
		"Seçenekler", "Dil", "Müzik", "Geri", "Sol/Sağ: değiştir    B: Tamam    A: geri",
		"Kullanıcı Bölümü", "Deneme Bölümü", "Bölüm 1: Yeniden", "Bölüm 1: Aynalı",
		"Devam: Yeniden", "Devam: Aynalı", "B: Tamam    A: geri",
		"Başla", "Devam", "Çıkış", "Duraklat", "Devam Et", "Ana Menü" } },
	/* Chinese forms */
	[ZG_CHINESE] = { "zh_CN", "zh_CN", "简体中文", {
		"选项", "语言", "音乐", "返回", "←→ 更改   B 确定   A 返回",
		"用户关卡", "试玩关卡", "第1关 重构版", "第1关 镜像版",
		"继续重构版", "继续镜像版", "B 确定   A 返回",
		"开始", "继续", "退出", "暂停", "继续游戏", "返回标题" } },
	/* end of Chinese forms */
};

#endif
