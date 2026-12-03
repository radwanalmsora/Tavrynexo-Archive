// Tavrynexo Archive - UI strings: English, Arabic, Chinese (Simplified), Japanese
#pragma once
#include <string>

enum class Lang { EN = 0, AR = 1, ZH = 2, JA = 3 };

#define TVX_STRINGS(X) \
X(MFile,      L"File", L"ملف", L"文件", L"ファイル") \
X(MCommands,  L"Commands", L"أوامر", L"命令", L"コマンド") \
X(MTools,     L"Tools", L"أدوات", L"工具", L"ツール") \
X(MFavorites, L"Favorites", L"المفضلة", L"收藏夹", L"お気に入り") \
X(MOptions,   L"Options", L"خيارات", L"选项", L"オプション") \
X(MHelp,      L"Help", L"مساعدة", L"帮助", L"ヘルプ") \
X(Open,       L"Open archive...\tCtrl+O", L"فتح أرشيف...\tCtrl+O", L"打开压缩文件...\tCtrl+O", L"アーカイブを開く...\tCtrl+O") \
X(Close,      L"Close archive", L"إغلاق الأرشيف", L"关闭压缩文件", L"アーカイブを閉じる") \
X(Exit,       L"Exit", L"خروج", L"退出", L"終了") \
X(Add,        L"Add", L"إضافة", L"添加", L"追加") \
X(Extract,    L"Extract To", L"استخراج إلى", L"解压到", L"展開先") \
X(Test,       L"Test", L"اختبار", L"测试", L"テスト") \
X(View,       L"View", L"عرض", L"查看", L"表示") \
X(Delete,     L"Delete", L"حذف", L"删除", L"削除") \
X(Find,       L"Find", L"بحث", L"查找", L"検索") \
X(Wizard,     L"Wizard", L"المعالج", L"向导", L"ウィザード") \
X(Info,       L"Info", L"معلومات", L"信息", L"情報") \
X(VirusScan,  L"VirusScan", L"فحص الفيروسات", L"病毒扫描", L"ウイルススキャン") \
X(Comment,    L"Comment", L"تعليق", L"注释", L"コメント") \
X(Sfx,        L"SFX", L"ذاتي الاستخراج", L"自解压", L"SFX") \
X(Repair,     L"Repair", L"إصلاح", L"修复", L"修復") \
X(SelectAll,  L"Select all\tCtrl+A", L"تحديد الكل\tCtrl+A", L"全选\tCtrl+A", L"すべて選択\tCtrl+A") \
X(Refresh,    L"Refresh\tF5", L"تحديث\tF5", L"刷新\tF5", L"最新の情報に更新\tF5") \
X(Language,   L"Language", L"اللغة", L"语言", L"言語") \
X(ShellOn,    L"Integrate into Windows Explorer", L"الدمج في مستكشف ويندوز", L"集成到资源管理器", L"エクスプローラーに統合") \
X(ShellOff,   L"Remove Explorer integration", L"إزالة الدمج من المستكشف", L"移除资源管理器集成", L"エクスプローラー統合を解除") \
X(About,      L"About Tavrynexo Archive...", L"حول Tavrynexo Archive...", L"关于 Tavrynexo Archive...", L"Tavrynexo Archive について...") \
X(CtxAdd,     L"Add to archive (Tavrynexo)", L"إضافة إلى أرشيف (Tavrynexo)", L"添加到压缩文件 (Tavrynexo)", L"アーカイブに追加 (Tavrynexo)") \
X(CtxExtract, L"Extract to folder (Tavrynexo)", L"استخراج إلى مجلد (Tavrynexo)", L"解压到文件夹 (Tavrynexo)", L"フォルダーに展開 (Tavrynexo)") \
X(ColName,    L"Name", L"الاسم", L"名称", L"名前") \
X(ColSize,    L"Size", L"الحجم", L"大小", L"サイズ") \
X(ColPacked,  L"Packed", L"المضغوط", L"压缩后", L"圧縮後") \
X(ColType,    L"Type", L"النوع", L"类型", L"種類") \
X(ColModified,L"Modified", L"تاريخ التعديل", L"修改时间", L"更新日時") \
X(ColCRC,     L"CRC32", L"CRC32", L"CRC32", L"CRC32") \
X(TypeFolder, L"File folder", L"مجلد ملفات", L"文件夹", L"ファイル フォルダー") \
X(TypeZip,    L"ZIP archive", L"أرشيف ZIP", L"ZIP 压缩文件", L"ZIP アーカイブ") \
X(ThisPC,     L"This PC", L"هذا الكمبيوتر", L"此电脑", L"PC") \
X(AddrArcFmt, L"{0} - {2}, unpacked size {1} bytes", L"{0} - {2}، الحجم بعد الفك {1} بايت", L"{0} - {2}，解压后大小 {1} 字节", L"{0} - {2}、展開後サイズ {1} バイト") \
X(TypeArc,    L"{0} archive", L"أرشيف {0}", L"{0} 压缩文件", L"{0} アーカイブ") \
X(FormatLbl,  L"Archive format", L"صيغة الأرشيف", L"压缩格式", L"アーカイブ形式") \
X(EncLbl,     L"Encryption method", L"طريقة التشفير", L"加密方式", L"暗号化方式") \
X(EncZip,     L"ZipCrypto (legacy)", L"ZipCrypto (قديم)", L"ZipCrypto (旧式)", L"ZipCrypto (旧式)") \
X(EncAes,     L"AES-256 (recommended)", L"AES-256 (موصى به)", L"AES-256 (推荐)", L"AES-256 (推奨)") \
X(MsgZipOnly, L"This command is available for ZIP archives only.", L"هذا الأمر متاح لأرشيفات ZIP فقط.", L"此命令仅适用于 ZIP 压缩文件。", L"このコマンドは ZIP アーカイブでのみ使用できます。") \
X(StatArc,    L"Total {0} folders, {1} files, {2} bytes", L"الإجمالي {0} مجلدات، {1} ملفات، {2} بايت", L"共 {0} 个文件夹，{1} 个文件，{2} 字节", L"合計 {0} フォルダー、{1} ファイル、{2} バイト") \
X(StatFs,     L"Total {0} bytes in {1} files", L"الإجمالي {0} بايت في {1} ملفات", L"共 {1} 个文件，{0} 字节", L"合計 {1} ファイル、{0} バイト") \
X(StatFsDir,  L"Total {2} folders, {0} bytes in {1} files", L"الإجمالي {2} مجلدات، {0} بايت في {1} ملفات", L"共 {2} 个文件夹，{1} 个文件，{0} 字节", L"合計 {2} フォルダー、{1} ファイル、{0} バイト") \
X(StatSel,    L"Selected {0} items, {1} bytes", L"تم تحديد {0} عناصر، {1} بايت", L"已选择 {0} 项，{1} 字节", L"{0} 個を選択、{1} バイト") \
X(OK,         L"OK", L"موافق", L"确定", L"OK") \
X(Cancel,     L"Cancel", L"إلغاء", L"取消", L"キャンセル") \
X(HelpBtn,    L"Help", L"مساعدة", L"帮助", L"ヘルプ") \
X(Browse,     L"Browse...", L"استعراض...", L"浏览...", L"参照...") \
X(AddTitle,   L"Archive name and parameters", L"اسم الأرشيف والمعاملات", L"压缩文件名和参数", L"アーカイブ名とパラメーター") \
X(ArcName,    L"Archive name", L"اسم الأرشيف", L"压缩文件名", L"アーカイブ名") \
X(Level,      L"Compression method", L"طريقة الضغط", L"压缩方式", L"圧縮方法") \
X(LvStore,    L"Store", L"تخزين فقط", L"存储", L"格納") \
X(LvFastest,  L"Fastest", L"الأسرع", L"最快", L"最速") \
X(LvFast,     L"Fast", L"سريع", L"较快", L"高速") \
X(LvNormal,   L"Normal", L"عادي", L"标准", L"標準") \
X(LvGood,     L"Good", L"جيد", L"较好", L"良好") \
X(LvBest,     L"Best", L"الأفضل", L"最好", L"最高") \
X(Password,   L"Password (ZipCrypto)", L"كلمة المرور (ZipCrypto)", L"密码 (ZipCrypto)", L"パスワード (ZipCrypto)") \
X(ShowPw,     L"Show password", L"إظهار كلمة المرور", L"显示密码", L"パスワードを表示") \
X(DelSrc,     L"Delete files after archiving", L"حذف الملفات بعد الأرشفة", L"压缩后删除原文件", L"圧縮後にファイルを削除") \
X(TestAfter,  L"Test archived files", L"اختبار الملفات المؤرشفة", L"测试已压缩的文件", L"圧縮したファイルをテスト") \
X(CommentLbl, L"Archive comment", L"تعليق الأرشيف", L"压缩文件注释", L"アーカイブのコメント") \
X(ExtTitle,   L"Extraction path and options", L"مسار الاستخراج والخيارات", L"解压路径和选项", L"展開先とオプション") \
X(DestPath,   L"Destination path (will be created if does not exist)", L"مسار الوجهة (سيتم إنشاؤه إن لم يكن موجودًا)", L"目标路径 (不存在时将自动创建)", L"展開先 (存在しない場合は作成されます)") \
X(OwMode,     L"Overwrite mode", L"وضع الاستبدال", L"覆盖模式", L"上書きモード") \
X(OwAsk,      L"Ask before overwrite", L"اسأل قبل الاستبدال", L"覆盖前询问", L"上書き前に確認") \
X(OwAll,      L"Overwrite without prompt", L"استبدال دون سؤال", L"无提示覆盖", L"確認なしで上書き") \
X(OwSkip,     L"Skip existing files", L"تخطي الملفات الموجودة", L"跳过已存在的文件", L"既存のファイルをスキップ") \
X(OwRename,   L"Rename automatically", L"إعادة تسمية تلقائيًا", L"自动重命名", L"自動的に名前を変更") \
X(OpenExp,    L"Display files in Explorer", L"عرض الملفات في المستكشف", L"在资源管理器中显示文件", L"エクスプローラーでファイルを表示") \
X(PwTitle,    L"Enter password", L"أدخل كلمة المرور", L"输入密码", L"パスワードの入力") \
X(PwFor,      L"Enter password for the encrypted archive\n{0}", L"أدخل كلمة المرور للأرشيف المشفّر\n{0}", L"请输入加密压缩文件的密码\n{0}", L"暗号化されたアーカイブのパスワードを入力\n{0}") \
X(InfoTitle,  L"Archive information", L"معلومات الأرشيف", L"压缩文件信息", L"アーカイブ情報") \
X(IType,      L"Archive type", L"نوع الأرشيف", L"压缩类型", L"アーカイブ形式") \
X(IFolders,   L"Total folders", L"إجمالي المجلدات", L"文件夹总数", L"フォルダー数") \
X(IFiles,     L"Total files", L"إجمالي الملفات", L"文件总数", L"ファイル数") \
X(ISize,      L"Total size", L"الحجم الكلي", L"总大小", L"合計サイズ") \
X(IPacked,    L"Packed size", L"الحجم المضغوط", L"压缩后大小", L"圧縮後サイズ") \
X(IRatio,     L"Ratio", L"نسبة الضغط", L"压缩率", L"圧縮率") \
X(IEnc,       L"Encryption", L"التشفير", L"加密", L"暗号化") \
X(IComment,   L"Main comment", L"التعليق الرئيسي", L"主注释", L"コメント") \
X(IOffset,    L"SFX module size", L"حجم وحدة SFX", L"自解压模块大小", L"SFX モジュールサイズ") \
X(IPresent,   L"Present", L"موجود", L"有", L"あり") \
X(IAbsent,    L"Absent", L"غير موجود", L"无", L"なし") \
X(WizTitle,   L"Wizard: Choose the operation", L"المعالج: اختر العملية", L"向导：选择操作", L"ウィザード: 操作を選択") \
X(WizHelp,    L"Please choose what you wish to do and press \"Next\" button.", L"يرجى اختيار ما تريد فعله ثم اضغط زر \"التالي\".", L"请选择您要执行的操作，然后点击“下一步”按钮。", L"実行する操作を選択して「次へ」を押してください。") \
X(WizUnpack,  L"Unpack an archive", L"فك أرشيف", L"解压压缩文件", L"アーカイブを展開する") \
X(WizCreate,  L"Create a new archive", L"إنشاء أرشيف جديد", L"创建新的压缩文件", L"新しいアーカイブを作成する") \
X(WizAddEx,   L"Add files to already existing archive", L"إضافة ملفات إلى أرشيف موجود", L"向现有压缩文件添加文件", L"既存のアーカイブにファイルを追加する") \
X(Next,       L"Next >", L"التالي >", L"下一步 >", L"次へ >") \
X(FindTitle,  L"Find", L"بحث", L"查找", L"検索") \
X(FindLbl,    L"Find files whose name contains:", L"ابحث عن الملفات التي يحتوي اسمها على:", L"查找名称包含以下内容的文件：", L"名前に次を含むファイルを検索:") \
X(CmtTitle,   L"Archive comment", L"تعليق الأرشيف", L"压缩文件注释", L"アーカイブのコメント") \
X(AboutBody,  L"Tavrynexo Archive 1.1\nA fast, offline archiver: ZIP (AES-256), 7z, TAR, TAR.GZ.\n\nNo internet connection required.", L"Tavrynexo Archive 1.1\nأداة أرشفة سريعة دون إنترنت: ZIP (AES-256) و7z و TAR و TAR.GZ.\n\nلا يتطلب اتصالًا بالإنترنت.", L"Tavrynexo Archive 1.1\n快速的离线压缩工具：ZIP (AES-256)、7z、TAR、TAR.GZ。\n\n无需联网。", L"Tavrynexo Archive 1.1\n高速なオフライン アーカイバー: ZIP (AES-256)、7z、TAR、TAR.GZ。\n\nインターネット接続は不要です。") \
X(PrgExtract, L"Extracting", L"جارٍ الاستخراج", L"正在解压", L"展開中") \
X(PrgAdd,     L"Adding", L"جارٍ الإضافة", L"正在添加", L"追加中") \
X(PrgTest,    L"Testing", L"جارٍ الاختبار", L"正在测试", L"テスト中") \
X(PrgRepair,  L"Repairing", L"جارٍ الإصلاح", L"正在修复", L"修復中") \
X(MsgSelect,  L"Please select files or folders first.", L"يرجى تحديد ملفات أو مجلدات أولًا.", L"请先选择文件或文件夹。", L"先にファイルまたはフォルダーを選択してください。") \
X(MsgNoArc,   L"Select an archive first.", L"حدّد أرشيفًا أولًا.", L"请先选择一个压缩文件。", L"先にアーカイブを選択してください。") \
X(MsgTestOk,  L"No errors found in {0} files.", L"لم يتم العثور على أخطاء في {0} ملف.", L"在 {0} 个文件中未发现错误。", L"{0} 個のファイルにエラーはありません。") \
X(MsgTestBad, L"{0} errors found. First problem: {1}", L"تم العثور على {0} أخطاء. أول مشكلة: {1}", L"发现 {0} 个错误。第一个问题：{1}", L"{0} 件のエラーが見つかりました。最初の問題: {1}") \
X(MsgWrongPw, L"Wrong password.", L"كلمة المرور غير صحيحة.", L"密码错误。", L"パスワードが正しくありません。") \
X(MsgUnsup,   L"Unsupported archive feature (ZIP64, password-protected 7z, or an unknown compression method).", L"ميزة غير مدعومة (ZIP64 أو 7z بكلمة مرور أو طريقة ضغط غير معروفة).", L"不支持的压缩特性 (ZIP64、带密码的 7z 或未知压缩方法)。", L"未対応の機能です (ZIP64、パスワード付き 7z、または不明な圧縮方式)。") \
X(MsgCorrupt, L"The archive is corrupt. Try the Repair command.", L"الأرشيف تالف. جرّب أمر الإصلاح.", L"压缩文件已损坏。请尝试“修复”命令。", L"アーカイブが破損しています。修復コマンドをお試しください。") \
X(MsgIo,      L"A file read/write error occurred.", L"حدث خطأ في قراءة/كتابة الملف.", L"发生文件读写错误。", L"ファイルの読み書きエラーが発生しました。") \
X(MsgDelArc,  L"Delete the selected items from the archive?", L"حذف العناصر المحددة من الأرشيف؟", L"从压缩文件中删除所选项目？", L"選択した項目をアーカイブから削除しますか？") \
X(MsgDelFs,   L"Move the selected items to the Recycle Bin?", L"نقل العناصر المحددة إلى سلة المحذوفات؟", L"将所选项目移至回收站？", L"選択した項目をごみ箱に移動しますか？") \
X(MsgRepOk,   L"{0} files recovered.\nSaved as:\n{1}", L"تم استرداد {0} ملفات.\nتم الحفظ باسم:\n{1}", L"已恢复 {0} 个文件。\n保存为：\n{1}", L"{0} 個のファイルを回復しました。\n保存先:\n{1}") \
X(MsgRepNone, L"Nothing could be recovered.", L"تعذّر استرداد أي شيء.", L"无法恢复任何内容。", L"回復できるものがありませんでした。") \
X(MsgSfxOk,   L"Self-extracting archive created:\n{0}", L"تم إنشاء أرشيف ذاتي الاستخراج:\n{0}", L"已创建自解压文件：\n{0}", L"自己展開アーカイブを作成しました:\n{0}") \
X(MsgExtOk,   L"Extracted {0} items, {1} failed.", L"تم استخراج {0} عنصرًا، وفشل {1}.", L"已解压 {0} 项，失败 {1} 项。", L"{0} 件を展開しました。失敗: {1} 件。") \
X(MsgOver,    L"File already exists:\n{0}\n\nYes = replace, No = skip, Cancel = stop.", L"الملف موجود بالفعل:\n{0}\n\nنعم = استبدال، لا = تخطي، إلغاء = إيقاف.", L"文件已存在：\n{0}\n\n是 = 替换，否 = 跳过，取消 = 停止。", L"ファイルは既に存在します:\n{0}\n\nはい = 置換、いいえ = スキップ、キャンセル = 中止") \
X(MsgVirusOk, L"Windows Security found no threats.", L"لم يعثر أمان ويندوز على أي تهديدات.", L"Windows 安全中心未发现威胁。", L"Windows セキュリティは脅威を検出しませんでした。") \
X(MsgVirusBad,L"Windows Security reported a possible threat (code {0}).", L"أبلغ أمان ويندوز عن تهديد محتمل (الرمز {0}).", L"Windows 安全中心报告了可能的威胁 (代码 {0})。", L"Windows セキュリティが脅威の可能性を報告しました (コード {0})。") \
X(MsgVirusNA, L"Windows Security command-line scanner was not found on this PC.", L"لم يتم العثور على ماسح أمان ويندوز على هذا الجهاز.", L"此电脑上未找到 Windows 安全中心命令行扫描程序。", L"この PC で Windows セキュリティのスキャナーが見つかりません。") \
X(MsgShellDone,L"Explorer integration updated.", L"تم تحديث الدمج مع المستكشف.", L"资源管理器集成已更新。", L"エクスプローラー統合を更新しました。") \
X(MsgOpenFail,L"Cannot open this archive.", L"تعذّر فتح هذا الأرشيف.", L"无法打开此压缩文件。", L"このアーカイブを開けません。") \
X(MsgFound,   L"{0} matching items selected.", L"تم تحديد {0} عناصر مطابقة.", L"已选中 {0} 个匹配项。", L"{0} 件の一致する項目を選択しました。")

enum class Str {
#define X(id, e, a, z, j) id,
    TVX_STRINGS(X)
#undef X
    Count
};

inline const wchar_t* tr(Lang l, Str s) {
    static const wchar_t* const tbl[][4] = {
#define X(id, e, a, z, j) { e, a, z, j },
        TVX_STRINGS(X)
#undef X
    };
    return tbl[(int)s][(int)l];
}
