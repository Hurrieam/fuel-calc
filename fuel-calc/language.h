#pragma once
#include <windows.h>
#include <string>
#include <string_view>

namespace lang {
// Values are saved in the user's settings. Append new languages to preserve existing choices.
enum class Language : DWORD {
    System, English, Simplified, Traditional, Japanese, Korean, French, German, Spanish, Russian, Count
};
inline Language current = Language::English;
inline std::wstring region;

constexpr wchar_t DecimalMark(Language language, std::wstring_view country) {
    if (language == Language::System) return 0;
    if (language == Language::French || language == Language::Russian ||
        (language == Language::German && country != L"CH") ||
        (language == Language::Spanish && country != L"MX")) return L',';
    return L'.';
}

// Accept ungrouped display text only. Keep fractional digits and exponents intact.
inline std::wstring FormatNumbers(std::wstring_view text) {
    const bool chinese = current == Language::Simplified || current == Language::Traditional;
    const size_t group = chinese ? 4 : 3;
    const bool indian = current == Language::English && region == L"IN";
    const bool mexican = current == Language::Spanish && region == L"MX";
    const bool swissGerman = current == Language::German && region == L"CH";
    const wchar_t separator = swissGerman ? L'’' : mexican ? L',' :
        current == Language::French ? (region == L"CA" ? L'\u00A0' : L'\u202F') :
        current == Language::Russian ? L'\u00A0' :
        current == Language::German || current == Language::Spanish ? L'.' : L',';
    const wchar_t decimal = DecimalMark(current, region);
    std::wstring result;
    for (size_t i = 0; i < text.size();) {
        if (text[i] < L'0' || text[i] > L'9') {
            result += text[i++];
            continue;
        }
        const size_t start = i;
        while (i < text.size() && text[i] >= L'0' && text[i] <= L'9') ++i;
        size_t prefix = start;
        if (prefix && (text[prefix - 1] == L'-' || text[prefix - 1] == L'+')) --prefix;
        const bool exponent = prefix && (text[prefix - 1] == L'e' || text[prefix - 1] == L'E' || text[prefix - 1] == L'^');
        const bool grouped = !exponent && !(current == Language::Spanish && !mexican && i - start == 4);
        for (size_t j = start; j < i; ++j) {
            const auto remaining = i - j;
            const bool boundary = indian ? remaining >= 3 && (remaining - 3) % 2 == 0 : remaining % group == 0;
            if (grouped && j != start && boundary) result += separator;
            result += text[j];
        }
        if (i + 1 < text.size() && text[i] == L'.' && text[i + 1] >= L'0' && text[i + 1] <= L'9') {
            result += decimal;
            ++i;
            while (i < text.size() && text[i] >= L'0' && text[i] <= L'9') result += text[i++];
        }
    }
    return result;
}
inline constexpr LPCWSTR names[] = {
    L"", L"English", L"简体中文", L"繁體中文", L"日本語", L"한국어", L"Français", L"Deutsch", L"Español", L"Русский"
};
static_assert(_countof(names) == static_cast<DWORD>(Language::Count));

constexpr Language Resolve(LANGID id) {
    switch (PRIMARYLANGID(id)) {
    case LANG_JAPANESE: return Language::Japanese;
    case LANG_KOREAN: return Language::Korean;
    case LANG_FRENCH: return Language::French;
    case LANG_GERMAN: return Language::German;
    case LANG_SPANISH: return Language::Spanish;
    case LANG_RUSSIAN: return Language::Russian;
    case LANG_CHINESE:
        switch (SUBLANGID(id)) {
        case SUBLANG_CHINESE_TRADITIONAL:
        case SUBLANG_CHINESE_HONGKONG:
        case SUBLANG_CHINESE_MACAU:
        case 0x1f: // zh-Hant
            return Language::Traditional;
        default:
            return Language::Simplified;
        }
    default: return Language::English;
    }
}

struct Text {
    LPCWSTR translations[_countof(names) - 1];

    template<class... Strings>
    consteval Text(Strings... strings) : translations{ strings... } {
        static_assert(sizeof...(strings) == _countof(names) - 1);
    }

    LPCWSTR operator()() const {
        const DWORD index = static_cast<DWORD>(current);
        return translations[index > 0 && index < _countof(names) ? index - 1 : 0];
    }
};

// Each entry follows the menu order, excluding System.
inline constexpr Text filter {
    L"CSV Files\0*.csv\0All Files\0*.*\0",
    L"CSV 文件\0*.csv\0所有文件\0*.*\0",
    L"CSV 檔案\0*.csv\0所有檔案\0*.*\0",
    L"CSV ファイル\0*.csv\0すべてのファイル\0*.*\0",
    L"CSV 파일\0*.csv\0모든 파일\0*.*\0",
    L"Fichiers CSV\0*.csv\0Tous les fichiers\0*.*\0",
    L"CSV-Dateien\0*.csv\0Alle Dateien\0*.*\0",
    L"Archivos CSV\0*.csv\0Todos los archivos\0*.*\0",
    L"Файлы CSV\0*.csv\0Все файлы\0*.*\0"
};
inline constexpr Text largeFile {
    L"The selected CSV exceeds the 64 MB import limit. Split it into smaller files and try again.",
    L"CSV 文件超过 64 MB，请拆分后重试。",
    L"CSV 檔案超過 64 MB，請分割後再試。",
    L"CSV ファイルが 64 MB を超えています。ファイルを分割してから再試行してください。",
    L"CSV 파일이 64MB를 초과합니다. 파일을 나눈 후 다시 시도하세요.",
    L"Le fichier CSV dépasse 64 Mo. Divisez-le en plusieurs fichiers et réessayez.",
    L"Die CSV-Datei ist größer als 64 MB. Teilen Sie sie auf und versuchen Sie es erneut.",
    L"El CSV supera los 64 MB. Divídalo en archivos más pequeños y vuelva a intentarlo.",
    L"Размер файла CSV превышает 64 МБ. Разделите его на несколько файлов и повторите попытку."
};
inline constexpr Text csvPage {
    L"Encoding", L"文件编码", L"檔案編碼", L"文字コード", L"인코딩", L"Encodage", L"Zeichensatz", L"Codificación", L"Кодировка"
};
inline constexpr Text csvTrip {
    L"Trip distance", L"单次里程", L"單次里程", L"区間距離", L"구간 거리", L"Par trajet", L"Einzelstrecke", L"Por trayecto", L"За поездку"
};
inline constexpr Text csvOdo {
    L"Odometer", L"累计里程表", L"累計里程表", L"積算走行距離", L"누적 주행 거리", L"Compteur", L"Kilometerzähler", L"Odómetro", L"Одометр"
};
inline constexpr Text limitKm { L"Alert (km)", L"提醒阈值（公里）", L"提醒門檻（公里）", L"警告距離 (km)", L"경고 기준 (km)", L"Alerte (km)", L"Warnung (km)", L"Alerta (km)", L"Порог (км)" };
inline constexpr Text period { L"Period", L"统计时段", L"統計期間", L"集計期間", L"기간", L"Période", L"Zeitraum", L"Periodo", L"Период" };
inline constexpr Text alias { L"Vehicle aliases", L"车辆别名", L"車輛別名", L"車両の別名", L"차량 별칭", L"Alias véhicule", L"Fahrzeugnamen", L"Alias de vehículo", L"Псевдонимы авто" };
inline constexpr Text bridge { L"Bridge gaps", L"跨过断点", L"跨越斷點", L"欠落区間を含む", L"누락 구간 포함", L"Relier les relevés", L"Lücken überbrücken", L"Unir intervalos", L"Учитывать пропуски" };
inline constexpr Text restart { L"Restart after gap", L"断点后重新起算", L"斷點後重新起算", L"欠落後に再開", L"누락 후 새로 시작", L"Repartir après rupture", L"Nach Lücke neu starten", L"Reiniciar tras salto", L"Начать заново" };
inline constexpr Text rebase { L"New baseline after gap", L"断点后的新起点", L"斷點後的新起點", L"欠落後の起点", L"누락 후 시작점", L"Nouvelle base", L"Neuer Startwert", L"Nueva base", L"Новая база" };
inline constexpr Text badAlias { L"Check aliases (A=B)", L"请检查别名（A=B）", L"請檢查別名（A=B）", L"別名を確認 (A=B)", L"별칭 확인 (A=B)", L"Vérifiez les alias (A=B)", L"Aliasse prüfen (A=B)", L"Revise alias (A=B)", L"Проверьте имена (A=B)" };
inline constexpr Text badPeriod { L"Check period and dates", L"请检查统计时段及日期", L"請檢查統計期間與日期", L"期間と日付を確認", L"기간 및 날짜 확인", L"Vérifiez la période", L"Zeitraum prüfen", L"Revise el periodo", L"Проверьте период" };
inline constexpr Text applyView { L"Apply & preview", L"应用并预览", L"套用並預覽", L"適用して確認", L"적용 및 미리 보기", L"Appliquer", L"Übernehmen", L"Aplicar", L"Применить" };
inline constexpr Text exportFile { L"Export results as CSV", L"导出计算结果 CSV", L"匯出計算結果 CSV", L"計算結果をCSV出力", L"결과 CSV 내보내기", L"Exporter en CSV", L"CSV exportieren", L"Exportar CSV", L"Экспорт CSV" };
inline constexpr Text exportFail { L"Cannot save. Choose another file.", L"无法保存，请选择其他文件。", L"無法儲存，請選擇其他檔案。", L"別のファイルに保存してください。", L"다른 파일을 선택하세요.", L"Choisissez un autre fichier.", L"Andere Datei wählen.", L"Elija otro archivo.", L"Выберите другой файл." };
inline constexpr Text alertReached { L"Distance alert", L"里程达到提醒阈值", L"里程達到提醒門檻", L"距離警告", L"거리 경고", L"Alerte de distance", L"Streckenwarnung", L"Alerta de distancia", L"Предупреждение о пробеге" };
inline constexpr Text pickCars { L"Vehicles", L"筛选车辆", L"篩選車輛", L"車両を選択", L"차량 선택", L"Véhicules", L"Fahrzeuge", L"Vehículos", L"Автомобили" };
inline constexpr Text allCars { L"Select all", L"全选", L"全選", L"すべて選択", L"모두 선택", L"Tout sélectionner", L"Alle auswählen", L"Seleccionar todo", L"Выбрать все" };
inline constexpr Text noCars { L"Clear selection", L"取消全选", L"取消全選", L"選択解除", L"선택 해제", L"Tout désélectionner", L"Keine auswählen", L"Quitar selección", L"Снять выбор" };
inline constexpr Text estimateDays { L"Estimate by day", L"按天估算分摊", L"按天估算分攤", L"日割りで推計", L"일별 안분 추정", L"Estimation par jour", L"Tageweise schätzen", L"Estimar por día", L"Оценка по дням" };
inline constexpr Text privateFile { L"Private CSV", L"隐私 CSV", L"隱私 CSV", L"匿名 CSV", L"비공개 CSV", L"CSV anonymisé", L"Anonymisierte CSV", L"CSV anónimo", L"Анонимный CSV" };
inline constexpr Text numericFile { L"Numeric CSV", L"纯数值 CSV", L"純數值 CSV", L"数値 CSV", L"숫자 CSV", L"CSV numérique", L"Numerische CSV", L"CSV numérico", L"Числовой CSV" };
inline constexpr Text savePrefs { L"Could not save settings", L"无法保存偏好设置", L"無法儲存偏好", L"設定を保存できません", L"설정 저장 실패", L"Échec de sauvegarde", L"Speichern fehlgeschlagen", L"Error al guardar", L"Ошибка сохранения" };
inline constexpr Text startDay { L"Start date", L"开始日期", L"開始日期", L"開始日", L"시작일", L"Date de début", L"Startdatum", L"Fecha de inicio", L"Дата начала" };
inline constexpr Text distanceUnit { L"Distance unit", L"里程单位", L"里程單位", L"距離単位", L"거리 단위", L"Unité", L"Einheit", L"Unidad", L"Единица" };
inline constexpr Text moneyUnit { L"Currency", L"币种", L"幣別", L"通貨", L"통화", L"Devise", L"Währung", L"Moneda", L"Валюта" };
inline constexpr Text dayShare { L"Days included", L"计入天数", L"計入天數", L"対象日数", L"포함 일수", L"Jours retenus", L"Anteilige Tage", L"Días incluidos", L"Учтено дней" };
inline constexpr Text allDays { L"Total days", L"总天数", L"總天數", L"合計日数", L"총 일수", L"Jours totaux", L"Gesamttage", L"Días totales", L"Всего дней" };
inline constexpr Text noMatches { L"No matching vehicles or dates", L"未匹配到车辆或日期", L"無相符車輛或日期", L"該当車両・日付なし", L"일치하는 차량 또는 날짜 없음", L"Aucun résultat", L"Keine Treffer", L"Sin resultados", L"Нет совпадений" };
inline constexpr Text longTrip {
    L"Check distance ≥ 2,000 km", L"请核对里程，已达 2,000 公里", L"請核對里程，已達 2,000 公里", L"走行距離が2,000 km以上です", L"거리 확인 ≥ 2,000 km", L"Distance à vérifier ≥ 2 000 km", L"Strecke prüfen ≥ 2.000 km", L"Revisar distancia ≥ 2000 km", L"Проверьте пробег ≥ 2000 км"
};
inline constexpr Text gap {
    L"Skipped reading. The next interval may lack costs.", L"累计读数被跳过，后续区间可能少计费用。", L"略過累計讀數，後續可能少計費用。", L"積算値を除外しました。次の区間で費用が不足する可能性があります。", L"누적값 누락으로 다음 구간 비용이 적을 수 있습니다.", L"Relevé ignoré. Frais possiblement incomplets.", L"Stand übersprungen. Kosten eventuell unvollständig.", L"Lectura omitida. Puede faltar un gasto.", L"Пропуск показания. Возможен недоучёт затрат."
};
inline constexpr Text cacheList {
    L"Historical cache", L"历史汇率缓存", L"歷史匯率快取", L"過去のレートのキャッシュ", L"과거 환율 캐시", L"Cache des taux", L"Kursarchiv", L"Caché de tipos", L"Кэш курсов"
};
inline constexpr Text refreshDays {
    L"Refresh cached dates", L"刷新已缓存日期", L"更新快取日期", L"保存済みの日付を更新", L"캐시 날짜 새로 고침", L"Actualiser les dates", L"Kurse aktualisieren", L"Actualizar fechas", L"Обновить курсы"
};
inline constexpr Text clearDays {
    L"Clear historical cache?", L"清空历史汇率缓存？", L"清除歷史匯率快取？", L"過去のレートを消去しますか？", L"과거 환율 캐시 삭제?", L"Vider le cache des taux ?", L"Kursarchiv löschen?", L"¿Borrar caché de tipos?", L"Очистить кэш курсов?"
};
inline constexpr Text mixed {
    L"Per-row currency", L"逐行币种", L"逐列幣別", L"行別の通貨", L"행별 통화", L"Devises par ligne", L"Währung je Zeile", L"Moneda por fila", L"Валюта по строкам"
};
inline constexpr Text mixedTotal {
    L"Choose a common currency to total.", L"请选统一币种后汇总。", L"請選統一幣別再加總。", L"集計には共通通貨が必要です。", L"합계에 공통 통화가 필요합니다.", L"Choisissez une devise commune.", L"Einheitliche Währung erforderlich.", L"Elija una moneda común.", L"Выберите общую валюту."
};
inline constexpr Text fleet {
 L"Vehicle totals",L"分车辆统计",L"分車輛統計",L"車両別集計",L"차량별 통계",L"Totaux par véhicule",L"Fahrzeugstatistik",L"Totales por vehículo",L"Итоги по автомобилям"
};
inline constexpr Text audit {
 L"Historical rate details",L"逐笔历史汇率",L"逐筆歷史匯率",L"取引別の為替レート",L"거래별 환율",L"Détail des taux historiques",L"Historische Kurse je Fahrt",L"Detalle de tipos históricos",L"История курсов по операциям"
};
inline constexpr Text dayOrder {
 L"Date order",L"日期顺序",L"日期順序",L"日付形式",L"날짜 순서",L"Ordre de date",L"Datumsformat",L"Orden de fecha",L"Формат даты"
};
inline constexpr Text metaInvalid {
 L"Check time or reset marker",L"请检查时间或重置标记",L"請檢查時間或重設標記",L"時刻・リセットを確認",L"시간 또는 초기화 확인",L"Vérifiez heure ou remise à zéro",L"Uhrzeit oder Reset prüfen",L"Revise hora o reinicio",L"Проверьте время или сброс"
};
inline constexpr Text csvMeta {
 L"Check vehicle and date (YYYY-MM-DD)",L"请检查车辆和日期（年-月-日）",L"請檢查車輛及日期（年-月-日）",L"車両と日付を確認（年-月-日）",L"차량 및 날짜 확인 (연-월-일)",L"Vérifiez véhicule et date (AAAA-MM-JJ)",L"Fahrzeug und Datum prüfen (JJJJ-MM-TT)",L"Revise vehículo y fecha (AAAA-MM-DD)",L"Проверьте авто и дату (ГГГГ-ММ-ДД)"
};
inline constexpr Text historical {
 L"Transaction-date rates",L"按交易日汇率换算",L"按交易日匯率換算",L"取引日の為替レート",L"거래일 환율",L"Taux du jour de la transaction",L"Kurs am Buchungstag",L"Tipo de cambio del día",L"Курс на дату операции"
};
inline constexpr Text originalOnly {
 L"Missing date or rate · original currency",L"缺少日期或当日汇率 · 显示原币",L"缺日期或匯率 · 顯示原幣",L"日付・レート不足 · 元通貨",L"날짜 또는 환율 없음 · 원 통화",L"Date ou taux absent · devise initiale",L"Datum oder Kurs fehlt · Originalwährung",L"Falta fecha o tipo · moneda original",L"Нет даты или курса · исходная валюта"
};
inline constexpr Text csvStart {
    L"First reading is a baseline. Its cost is excluded.", L"首条有效读数仅作起点，其费用不计入。", L"首筆有效讀數僅作起點，費用不計入。", L"最初の有効な値は起点で、費用は含みません。", L"첫 유효 값은 시작점이며 비용은 제외됩니다.", L"Le premier relevé valide sert de base. Son coût est exclu.", L"Erster gültiger Stand als Startwert, ohne Kosten.", L"Se excluye el coste de la primera lectura válida.", L"Первое показание задаёт начало, его сумма исключается."
};
inline constexpr Text csvReadingError {
    L"Need at least two increasing readings within calculation limits.", L"需要至少两条严格递增且未超出计算范围的读数。", L"需要至少兩筆嚴格遞增且未超出計算範圍的讀數。", L"計算範囲内で増加する値が2件以上必要です。", L"계산 범위 내에서 증가하는 값이 두 개 이상 필요합니다.", L"Il faut deux relevés croissants ou plus dans les limites de calcul.", L"Mindestens zwei steigende Werte im Rechenbereich erforderlich.", L"Se necesitan dos o más lecturas crecientes dentro del rango.", L"Нужны хотя бы два возрастающих показания в пределах расчёта."
};
inline constexpr Text csvDup {
    L"Possible duplicates", L"疑似重复记录", L"疑似重複資料", L"重複候補", L"중복 의심", L"Doublons possibles", L"Mögliche Duplikate", L"Posibles duplicados", L"Возможные повторы"
};
inline constexpr Text csvKeep {
    L"Keep all", L"全部保留", L"全部保留", L"すべて保持", L"모두 유지", L"Tout garder", L"Alle behalten", L"Conservar todo", L"Оставить все"
};
inline constexpr Text csvOmit {
    L"Keep first match", L"重复项仅留首条", L"重複項僅留首筆", L"重複は先頭のみ", L"중복은 첫 행만", L"Premier par groupe", L"Erster je Gruppe", L"Primera de cada grupo", L"Первая в группе"
};
inline constexpr Text csvParsing {
    L"Reading CSV", L"正在解析 CSV", L"正在解析 CSV", L"CSV 読み込み中", L"CSV 읽는 중", L"Lecture CSV", L"CSV wird gelesen", L"Leyendo CSV", L"Чтение CSV"
};
inline constexpr Text csvWidth {
    L"Column count differs from the header", L"列数与表头不一致", L"欄數與標題不符", L"列数が見出しと異なります", L"열 수 불일치", L"Nombre de colonnes incorrect", L"Spaltenzahl abweichend", L"Número de columnas incorrecto", L"Число столбцов не совпадает"
};
inline constexpr Text csvMapping {
    L"Missing or duplicate distance or amount column", L"里程列或金额列缺失或重复", L"里程欄或金額欄缺失或重複", L"距離または金額の列が不足または重複", L"거리 또는 금액 열 누락 또는 중복", L"Colonne distance ou montant absente ou en double", L"Strecke oder Betrag fehlt oder ist doppelt", L"Falta o se repite la columna de distancia o importe", L"Столбец расстояния или суммы отсутствует или повторяется"
};
inline constexpr Text csvFormats {
    L"CSV formats and preview", L"CSV 格式与预览", L"CSV 格式與預覽", L"CSV 形式とプレビュー", L"CSV 형식 및 미리 보기", L"Formats et aperçu CSV", L"CSV-Formate und Vorschau", L"Formatos y vista previa CSV", L"Форматы и просмотр CSV"
};
inline constexpr Text csvErrors {
    L"Skipped rows", L"跳过的行与原因", L"略過的列與原因", L"除外行と理由", L"건너뛴 행과 이유", L"Lignes ignorées", L"Übersprungene Zeilen", L"Filas omitidas", L"Пропущенные строки"
};
inline constexpr Text csvSeparator {
    L"Column separator", L"列分隔符", L"欄位分隔符號", L"列区切り", L"열 구분자", L"Séparateur de colonnes", L"Spaltentrenner", L"Separador de columnas", L"Разделитель столбцов"
};
inline constexpr Text csvDistance {
    L"Distance format", L"里程数字格式", L"里程數字格式", L"距離の数値形式", L"거리 숫자 형식", L"Format de distance", L"Streckenformat", L"Formato de distancia", L"Формат расстояния"
};
inline constexpr Text csvCost {
    L"Amount format", L"金额数字格式", L"金額數字格式", L"金額の数値形式", L"금액 숫자 형식", L"Format du montant", L"Betragsformat", L"Formato de importe", L"Формат суммы"
};
inline constexpr Text csvAuto {
    L"Automatic", L"自动识别", L"自動偵測", L"自動判定", L"자동 감지", L"Automatique", L"Automatisch", L"Automático", L"Автоматически"
};
inline constexpr Text csvChoose {
    L"Choose a format for each field marked with ?", L"请为标有 ? 的项目选择格式", L"請為標有 ? 的項目選擇格式", L"? の項目の形式を選択してください", L"? 표시된 항목의 형식을 선택하세요", L"Choisissez le format des champs marqués ?", L"Format für Felder mit ? wählen", L"Elige el formato de los campos con ?", L"Выберите формат полей со знаком ?"
};
inline constexpr Text csvPreview {
    L"Preview · source → parsed values", L"预览 · 原文 → 解析值", L"預覽 · 原文 → 解析值", L"プレビュー · 元データ → 読み取り値", L"미리 보기 · 원본 → 변환값", L"Aperçu · source → valeurs lues", L"Vorschau · Quelle → Werte", L"Vista previa · origen → valores", L"Просмотр · исходные данные → значения"
};
inline constexpr Text csvCancel {
    L"Cancel", L"取消", L"取消", L"キャンセル", L"취소", L"Annuler", L"Abbrechen", L"Cancelar", L"Отмена"
};
inline constexpr Text csvClose {
    L"Close", L"关闭", L"關閉", L"閉じる", L"닫기", L"Fermer", L"Schließen", L"Cerrar", L"Закрыть"
};
inline constexpr Text csvRows {
    L"Rows", L"记录数", L"筆數", L"件数", L"행 수", L"Lignes", L"Zeilen", L"Filas", L"Строки"
};
inline constexpr Text csvConflict {
    L"Distance unit or currency differs from the previous header. Import stopped.", L"里程单位或币种与前面的表头不一致。已停止导入。", L"里程單位或幣別與先前標題不符。已停止匯入。", L"距離単位または通貨が異なるため読み込みを中止しました。", L"앞의 머리글과 단위 또는 통화가 달라 가져오기를 중단했습니다.", L"Unité ou devise différente de l’en-tête précédent. Import arrêté.", L"Abweichende Einheit oder Währung. Import abgebrochen.", L"Unidad o moneda distinta de la cabecera anterior. Importación cancelada.", L"Единица или валюта отличается от предыдущей. Импорт остановлен."
};
inline constexpr Text csvColumns {
    L"Expected two columns", L"应有两列", L"應有兩欄", L"2 列必要です", L"두 열 필요", L"Deux colonnes attendues", L"Zwei Spalten erwartet", L"Se requieren dos columnas", L"Нужно два столбца"
};
inline constexpr Text csvQuotes {
    L"Broken quotes or multiline field", L"引号损坏或字段跨行", L"引號錯誤或跨行欄位", L"引用符エラーまたは複数行", L"따옴표 오류 또는 여러 줄", L"Guillemets incorrects ou champ multiligne", L"Anführungszeichen oder mehrzeiliges Feld", L"Comillas incorrectas o campo multilínea", L"Ошибка кавычек или многострочное поле"
};
inline constexpr Text csvBadKm {
    L"Invalid distance (must be > 0)", L"里程无效，应大于 0", L"里程無效，應大於 0", L"距離が無効（正の値が必要）", L"거리 오류 (> 0)", L"Distance incorrecte (> 0)", L"Ungültige Strecke (> 0)", L"Distancia no válida (> 0)", L"Неверное расстояние (> 0)"
};
inline constexpr Text csvBadMoney {
    L"Invalid amount (must be ≥ 0)", L"金额无效，应大于或等于 0", L"金額無效，應大於或等於 0", L"金額が無効（0 以上）", L"금액 오류 (≥ 0)", L"Montant incorrect (≥ 0)", L"Ungültiger Betrag (≥ 0)", L"Importe no válido (≥ 0)", L"Неверная сумма (≥ 0)"
};
inline constexpr Text csvRejected {
    L"Marked invalid", L"含跳过词", L"含略過詞", L"除外語あり", L"제외 표시", L"Marquée invalide", L"Als ungültig markiert", L"Marcada no válida", L"Помечено как недействительное"
};
inline constexpr Text csvUnclear {
    L"Unclear note", L"备注不明确", L"備註不明", L"注記が不明", L"불명확한 메모", L"Note ambiguë", L"Unklare Anmerkung", L"Nota ambigua", L"Неясное примечание"
};
inline constexpr Text csvHeaderDelimiter {
    L"Header uses a different column separator.", L"表头与数据的分列符不一致。", L"標題與資料的分隔符號不同。", L"見出しの区切り文字が異なります。", L"머리글의 구분 기호가 다릅니다.", L"Le séparateur de l’en-tête est différent.", L"Die Kopfzeile hat ein anderes Trennzeichen.", L"La cabecera usa otro separador.", L"В заголовке другой разделитель."
};
inline constexpr Text csvSepError {
    L"Unsupported sep= declaration", L"不支持的 sep= 声明", L"不支援的 sep= 宣告", L"未対応の sep= 指定", L"지원하지 않는 sep= 선언", L"Déclaration sep= non prise en charge", L"Ungültige sep=-Angabe", L"Declaración sep= no admitida", L"Неизвестная директива sep="
};
inline constexpr Text csvDot {
    L"Auto · decimal point", L"自动 · 歧义时用点作小数点", L"自動 · 歧義時用點", L"自動 · 小数点は点", L"자동 · 소수점은 점", L"Auto · point décimal", L"Auto · Dezimalpunkt", L"Auto · punto decimal", L"Авто · точка"
};
inline constexpr Text csvComma {
    L"Auto · decimal comma", L"自动 · 歧义时用逗号作小数点", L"自動 · 歧義時用逗號", L"自動 · 小数点はコンマ", L"자동 · 소수점은 쉼표", L"Auto · virgule décimale", L"Auto · Dezimalkomma", L"Auto · coma decimal", L"Автоматически · запятая"
};
inline constexpr Text badHeader {
    L"Unknown or conflicting CSV units. Specify km or mi and one supported currency code. Previous data was kept.",
    L"表头的单位或币种不支持或有冲突。请标明 km 或 mi 和一个支持的币种代码。已保留原数据。",
    L"標題列的單位或幣別不支援或有衝突。請指定 km 或 mi 及一個支援的幣別代碼。已保留原資料。",
    L"見出しの単位または通貨が未対応か重複しています。km か mi と対応通貨コードを指定してください。以前のデータは保持されます。",
    L"지원하지 않거나 충돌하는 단위 또는 통화입니다. km 또는 mi와 지원 통화 코드 하나를 지정하세요. 이전 데이터는 유지됩니다.",
    L"Unités inconnues ou en conflit. Indiquez km ou mi et un seul code de devise pris en charge. Données précédentes conservées.",
    L"Unbekannte oder widersprüchliche Einheiten. Bitte km oder mi und einen unterstützten Währungscode angeben. Vorherige Daten bleiben erhalten.",
    L"Unidades desconocidas o contradictorias. Indica km o mi y un código de moneda admitido. Se conservan los datos anteriores.",
    L"Единицы или валюта не поддерживаются либо противоречат друг другу. Укажите km или mi и один код валюты. Старые данные сохранены.",
};
inline constexpr Text decimalPrompt {
    L"Which decimal separator applies to ambiguous values in this file? Yes = point (1.23), No = comma (1,23). Cancel stops the import.",
    L"文件中的数字有歧义。请选择小数点格式。“是”用点（1.23），“否”用逗号（1,23）。取消将停止导入。",
    L"檔案中的數字有歧義。「是」用小數點（1.23），「否」用逗號（1,23）。取消將停止匯入。",
    L"このファイルの曖昧な数値に使う小数点を選択してください。はい＝点（1.23）、いいえ＝コンマ（1,23）。キャンセルで中止します。",
    L"모호한 숫자의 소수점을 선택하세요. 예 = 점(1.23), 아니요 = 쉼표(1,23), 취소 = 가져오기 중단.",
    L"Séparateur décimal des nombres ambigus du fichier ? Oui = point (1.23), Non = virgule (1,23). Annuler arrête l’importation.",
    L"Dezimalzeichen für mehrdeutige Zahlen dieser Datei? Ja = Punkt (1.23), Nein = Komma (1,23). Abbrechen beendet den Import.",
    L"¿Qué separador decimal se usa en los números ambiguos? Sí = punto (1.23), No = coma (1,23). Cancelar detiene la importación.",
    L"Какой десятичный разделитель использовать для неоднозначных чисел? Да — точка (1.23), нет — запятая (1,23). Отмена прерывает импорт.",
};
inline constexpr Text dropCsv {
    L"Drop one CSV file at a time.",
    L"请一次拖入一个 CSV 文件。",
    L"請一次拖入一個 CSV 檔案。",
    L"CSV ファイルを 1 つずつドロップしてください。",
    L"CSV 파일을 한 번에 하나씩 놓으세요.",
    L"Déposez un seul fichier CSV à la fois.",
    L"Nur eine CSV-Datei auf einmal ablegen.",
    L"Suelta un solo archivo CSV cada vez.",
    L"Перетащите один файл CSV.",
};
inline constexpr Text error {
    L"Error",
    L"错误",
    L"錯誤",
    L"エラー",
    L"오류",
    L"Erreur",
    L"Fehler",
    L"Error",
    L"Ошибка"
};
inline constexpr Text openError {
    L"Cannot open the selected file.",
    L"无法打开所选文件。",
    L"無法開啟所選檔案。",
    L"選択したファイルを開けません。",
    L"선택한 파일을 열 수 없습니다.",
    L"Impossible d’ouvrir le fichier sélectionné.",
    L"Die ausgewählte Datei lässt sich nicht öffnen.",
    L"No se puede abrir el archivo seleccionado.",
    L"Не удалось открыть выбранный файл."
};
inline constexpr Text readError {
    L"An error occurred while reading the selected file.",
    L"读取文件时出错。",
    L"讀取檔案時發生錯誤。",
    L"ファイルの読み込み中にエラーが発生しました。",
    L"파일을 읽는 중 오류가 발생했습니다.",
    L"Une erreur est survenue lors de la lecture du fichier.",
    L"Beim Lesen der Datei ist ein Fehler aufgetreten.",
    L"Se produjo un error al leer el archivo.",
    L"Ошибка при чтении файла."
};
inline constexpr Text encoding {
    L"The file encoding is invalid or unsupported. Use UTF-8, UTF-16, or Chinese GBK (code page 936).",
    L"文件编码无效或不受支持，请使用 UTF-8、UTF-16 或 GBK（代码页 936）。",
    L"檔案編碼無效或不受支援，請使用 UTF-8、UTF-16 或 GBK（字碼頁 936）。",
    L"文字コードが無効または未対応です。UTF-8、UTF-16、GBK（コードページ 936）のいずれかを使用してください。",
    L"지원하지 않거나 잘못된 인코딩입니다. UTF-8, UTF-16 또는 GBK(코드 페이지 936)를 사용하세요.",
    L"Encodage non valide ou non pris en charge. Utilisez UTF-8, UTF-16 ou GBK (page de codes 936).",
    L"Ungültige oder nicht unterstützte Kodierung. Verwenden Sie UTF-8, UTF-16 oder GBK (Codepage 936).",
    L"Codificación no válida o incompatible. Use UTF-8, UTF-16 o GBK (página de códigos 936).",
    L"Недопустимая или неподдерживаемая кодировка. Используйте UTF-8, UTF-16 или GBK (кодовая страница 936)."
};
inline constexpr Text nulls {
    L"The file contains invalid null characters and cannot be imported.",
    L"文件包含无效的空字符，无法导入。",
    L"檔案包含無效的空字元，無法匯入。",
    L"ファイルに無効なヌル文字が含まれているため、読み込めません。",
    L"파일에 잘못된 널 문자가 있어 가져올 수 없습니다.",
    L"Le fichier contient des caractères nuls non valides et ne peut pas être importé.",
    L"Die Datei enthält ungültige Nullzeichen und kann nicht importiert werden.",
    L"El archivo contiene caracteres nulos no válidos y no se puede importar.",
    L"Файл содержит недопустимые нулевые символы. Импорт невозможен."
};
inline constexpr Text tooMany {
    L"The CSV contains more than 100,000 records. Split it into smaller files and try again.",
    L"记录超过 100,000 条，请拆分文件后重试。",
    L"資料超過 100,000 筆，請分割檔案後再試。",
    L"データが 100,000 件を超えています。ファイルを分割してから再試行してください。",
    L"데이터가 100,000건을 초과합니다. 파일을 나눈 후 다시 시도하세요.",
    L"Le fichier CSV contient plus de 100 000 entrées. Divisez-le et réessayez.",
    L"Die CSV-Datei enthält mehr als 100.000 Einträge. Teilen Sie sie auf und versuchen Sie es erneut.",
    L"El CSV contiene más de 100 000 registros. Divídalo y vuelva a intentarlo.",
    L"В файле CSV более 100 000 записей. Разделите его на несколько файлов и повторите попытку."
};
inline constexpr Text memory {
    L"Not enough memory to read or calculate the file. Existing data was kept.",
    L"内存不足，无法读取或计算。已保留原有数据。",
    L"記憶體不足，無法讀取或計算。已保留原有資料。",
    L"メモリ不足のため読み込みまたは計算ができません。既存のデータは保持されています。",
    L"메모리가 부족하여 파일을 읽거나 계산할 수 없습니다. 기존 데이터는 유지됩니다.",
    L"Mémoire insuffisante pour la lecture ou le calcul. Les données précédentes sont conservées.",
    L"Zu wenig Speicher zum Lesen oder Berechnen. Bisherige Daten bleiben erhalten.",
    L"Memoria insuficiente para leer el archivo o calcular los resultados. Se conservaron los datos anteriores.",
    L"Недостаточно памяти для чтения или расчёта. Прежние данные сохранены."
};
inline constexpr Text noRows {
    L"No valid rows found. Skipped %d row(s); marked invalid: %d; unclear note: %d. Existing data was kept.",
    L"没有有效记录。已跳过 %d 行，其中标记为无效的有 %d 行，备注不明确的有 %d 行。已保留原有数据。",
    L"沒有有效資料。已略過 %d 行，其中標記為無效的有 %d 行，備註不明確的有 %d 行。已保留原有資料。",
    L"有効な行がありません。スキップした行：%d 行（無効の印あり：%d 行、注記が不明確：%d 行）。既存のデータは保持されています。",
    L"유효한 행이 없습니다. 건너뛴 행 %d개 중 무효 표시 %d개, 불분명한 메모 %d개입니다. 기존 데이터는 유지됩니다.",
    L"Aucune ligne valide. Lignes ignorées : %d. Signalées comme non valides : %d. Note ambiguë : %d. Les données précédentes sont conservées.",
    L"Keine gültigen Zeilen. Übersprungen: %d. Als ungültig markiert: %d. Unklare Anmerkung: %d. Bisherige Daten bleiben erhalten.",
    L"No hay filas válidas. Filas omitidas: %d. Marcadas como no válidas: %d. Con notas ambiguas: %d. Se conservaron los datos anteriores.",
    L"Нет подходящих строк. Пропущено строк: %d. Помечено как недействительные: %d. С неясными примечаниями: %d. Прежние данные сохранены."
};
inline constexpr Text lines {
    L" Lines:",
    L" 行号：",
    L" 行號：",
    L" 行番号：",
    L" 행 번호:",
    L" Lignes :",
    L" Zeilen:",
    L" Filas:",
    L" Строки:"
};
inline constexpr Text failed {
    L"Import failed",
    L"导入失败",
    L"匯入失敗",
    L"読み込み失敗",
    L"가져오기 실패",
    L"Échec de l’importation",
    L"Import fehlgeschlagen",
    L"Error de importación",
    L"Ошибка импорта"
};
inline constexpr Text incomplete {
    L"The data was imported, but the list could not display every row. Calculation still includes all imported records.",
    L"已导入数据，但列表未能显示全部记录。所有导入的记录均已计入计算。",
    L"已匯入資料，但清單未能顯示所有資料。所有匯入的資料均已納入計算。",
    L"一部の行を表示できませんでした。読み込んだデータはすべて計算に含まれています。",
    L"일부 행을 표시하지 못했습니다. 가져온 데이터는 모두 계산에 포함됩니다.",
    L"Certaines lignes ne peuvent pas être affichées. Le calcul inclut toutes les données importées.",
    L"Einige Zeilen können nicht angezeigt werden. Alle importierten Einträge fließen in die Berechnung ein.",
    L"No se pueden mostrar todas las filas. El cálculo incluye todos los registros importados.",
    L"Не все строки удалось отобразить. В расчёте учтены все импортированные записи."
};
inline constexpr Text warning {
    L"Display warning",
    L"显示警告",
    L"顯示警告",
    L"表示に関する警告",
    L"표시 경고",
    L"Avertissement d’affichage",
    L"Anzeigeproblem",
    L"Aviso de visualización",
    L"Предупреждение об отображении"
};
inline constexpr Text summary {
    L"Imported %d record(s), including %d with informational notes; skipped %d row(s). Marked invalid: %d; unclear note: %d.",
    L"已导入 %d 条记录，其中 %d 条带有说明性备注。跳过 %d 行，其中标记为无效的有 %d 行，备注不明确的有 %d 行。",
    L"已匯入 %d 筆資料，其中 %d 筆附有說明性備註。略過 %d 行，其中標記為無效的有 %d 行，備註不明確的有 %d 行。",
    L"%d 件を読み込みました（うち補足情報付き：%d 件）。スキップした行：%d 行（無効の印あり：%d 行、注記が不明確：%d 行）。",
    L"%d건을 가져왔습니다(참고 메모 포함 %d건). 건너뛴 행 %d개 중 무효 표시 %d개, 불분명한 메모 %d개입니다.",
    L"Entrées importées : %d, dont %d avec une note informative. Lignes ignorées : %d. Signalées comme non valides : %d. Note ambiguë : %d.",
    L"Importierte Einträge: %d, davon %d mit Hinweisen. Übersprungene Zeilen: %d. Als ungültig markiert: %d. Unklare Anmerkung: %d.",
    L"Registros importados: %d, de los cuales %d tienen notas informativas. Filas omitidas: %d. Marcadas como no válidas: %d. Con notas ambiguas: %d.",
    L"Импортировано записей: %d, из них с пояснениями: %d. Пропущено строк: %d. Помечено как недействительные: %d. С неясными примечаниями: %d."
};
inline constexpr Text skipped {
    L"Import completed with warnings",
    L"导入完成，部分行已跳过",
    L"匯入完成，部分行已略過",
    L"読み込み完了（警告あり）",
    L"가져오기 완료(경고 있음)",
    L"Importation terminée avec avertissements",
    L"Import mit Warnungen abgeschlossen",
    L"Importación finalizada con advertencias",
    L"Импорт завершён с предупреждениями"
};
inline constexpr Text complete {
    L"Import complete",
    L"导入完成",
    L"匯入完成",
    L"読み込み完了",
    L"가져오기 완료",
    L"Importation terminée",
    L"Import abgeschlossen",
    L"Importación finalizada",
    L"Импорт завершён"
};
inline constexpr Text importFirst {
    L"Import a CSV file first.",
    L"请先导入 CSV 文件。",
    L"請先匯入 CSV 檔案。",
    L"先に CSV ファイルを読み込んでください。",
    L"먼저 CSV 파일을 가져오세요.",
    L"Importez d’abord un fichier CSV.",
    L"Importieren Sie zuerst eine CSV-Datei.",
    L"Importe primero un archivo CSV.",
    L"Сначала импортируйте файл CSV."
};
inline constexpr Text info {
    L"Information",
    L"提示",
    L"提示",
    L"お知らせ",
    L"알림",
    L"Information",
    L"Hinweis",
    L"Información",
    L"Информация"
};
inline constexpr Text folderError {
    L"Unable to open the folder containing the CSV file.",
    L"无法打开 CSV 文件所在的文件夹。",
    L"無法開啟 CSV 檔案所在的資料夾。",
    L"CSV ファイルのあるフォルダーを開けません。",
    L"CSV 파일이 있는 폴더를 열 수 없습니다.",
    L"Impossible d’ouvrir le dossier du fichier CSV.",
    L"Der Ordner der CSV-Datei lässt sich nicht öffnen.",
    L"No se puede abrir la carpeta del CSV.",
    L"Не удалось открыть папку с файлом CSV."
};
inline constexpr Text totalResources {
    L"Average: could not represent the totals with available system resources",
    L"系统资源不足，无法显示合计值",
    L"系統資源不足，無法顯示合計值",
    L"システムリソース不足のため合計を表示できません",
    L"시스템 리소스가 부족하여 합계를 표시할 수 없습니다",
    L"Ressources insuffisantes pour afficher les totaux",
    L"Zu wenig Systemressourcen zur Anzeige der Summen",
    L"Recursos insuficientes para mostrar los totales",
    L"Недостаточно ресурсов для отображения итогов"
};
inline constexpr Text totalPrecision {
    L"Average: totals exceed the supported decimal precision (4,096 digits)",
    L"合计值超出支持的精度（4,096 位）",
    L"合計值超出支援的精度（4,096 位）",
    L"合計が精度の上限（4,096 桁）を超えています",
    L"합계가 지원 정밀도(4,096자리)를 초과합니다",
    L"Les totaux dépassent la limite de précision de 4 096 chiffres",
    L"Die Summen überschreiten die Grenze von 4.096 Stellen",
    L"Los totales superan el límite de precisión de 4096 dígitos",
    L"Итоги превышают предел точности в 4096 цифр"
};
inline constexpr Text zero {
    L"Average: Total mileage is 0, cannot calculate",
    L"总里程为零，无法计算平均费用",
    L"總里程為零，無法計算平均費用",
    L"総走行距離が 0 のため平均を計算できません",
    L"총 주행 거리가 0이므로 평균을 계산할 수 없습니다",
    L"Distance totale nulle, calcul de la moyenne impossible",
    L"Gesamtstrecke ist 0 km. Kein Durchschnitt berechenbar",
    L"La distancia total es cero. No se puede calcular la media",
    L"Общий пробег равен нулю. Расчёт невозможен"
};
inline constexpr Text precision {
    L"Average: result exceeds the supported decimal precision (4,096 digits)",
    L"计算结果超出支持的精度（4,096 位）",
    L"計算結果超出支援的精度（4,096 位）",
    L"計算結果が精度の上限（4,096 桁）を超えています",
    L"결과가 지원 정밀도(4,096자리)를 초과합니다",
    L"Le résultat dépasse la limite de précision de 4 096 chiffres",
    L"Das Ergebnis überschreitet die Grenze von 4.096 Stellen",
    L"El resultado supera el límite de precisión de 4096 dígitos",
    L"Результат превышает предел точности в 4096 цифр"
};
inline constexpr Text resources {
    L"Average: could not represent the result with available system resources",
    L"系统资源不足，无法显示计算结果",
    L"系統資源不足，無法顯示計算結果",
    L"システムリソース不足のため結果を表示できません",
    L"시스템 리소스가 부족하여 결과를 표시할 수 없습니다",
    L"Ressources insuffisantes pour afficher le résultat",
    L"Zu wenig Systemressourcen zur Anzeige des Ergebnisses",
    L"Recursos insuficientes para mostrar el resultado",
    L"Недостаточно ресурсов для отображения результата"
};
inline constexpr Text average {
    L"Average: ",
    L"平均费用：",
    L"平均費用：",
    L"平均費用：",
    L"평균 비용: ",
    L"Coût moyen : ",
    L"Durchschnitt: ",
    L"Coste medio: ",
    L"В среднем: "
};
inline constexpr Text cost {
    L"km, Cost: ",
    L" 公里，费用：",
    L" 公里，費用：",
    L" km、費用：",
    L" km, 비용: ",
    L" km, coût : ",
    L" km, Kosten: ",
    L" km, coste: ",
    L" км, затраты: "
};
inline constexpr Text yuan {
    L" Yuan)",
    L" 元)",
    L" 元)",
    L" 元)",
    L" 위안)",
    L" CNY)",
    L" CNY)",
    L" CNY)",
    L" CNY)"
};
inline constexpr Text totalMemory {
    L"Average: not enough memory to calculate totals",
    L"内存不足，无法计算合计值",
    L"記憶體不足，無法計算合計值",
    L"メモリ不足のため合計を計算できません",
    L"메모리가 부족하여 합계를 계산할 수 없습니다",
    L"Mémoire insuffisante pour calculer les totaux",
    L"Zu wenig Speicher zum Berechnen der Summen",
    L"Memoria insuficiente para calcular los totales",
    L"Недостаточно памяти для расчёта итогов"
};
inline constexpr Text title {
    L"Fuel Consumption Calculator",
    L"油费计算器",
    L"油費計算機",
    L"燃料費計算機",
    L"연료비 계산기",
    L"Calcul des frais de carburant",
    L"Kraftstoffkostenrechner",
    L"Calculadora de gastos de combustible",
    L"Расчёт затрат на топливо"
};
inline constexpr Text system {
    L"Use system language",
    L"跟随系统",
    L"跟隨系統",
    L"システムの言語を使用",
    L"시스템 언어 사용",
    L"Langue du système",
    L"Systemsprache verwenden",
    L"Usar el idioma del sistema",
    L"Язык системы"
};
inline constexpr Text file {
    L"CSV file",
    L"CSV 文件",
    L"CSV 檔案",
    L"CSV",
    L"CSV 파일",
    L"CSV",
    L"CSV-Datei",
    L"CSV",
    L"CSV"
};
inline constexpr Text empty {
    L"No file selected",
    L"未选择文件",
    L"尚未選擇檔案",
    L"未選択",
    L"선택 안 함",
    L"Aucun fichier",
    L"Keine Datei",
    L"Sin archivo",
    L"Нет файла"
};
inline constexpr Text importCsv {
    L"Import CSV",
    L"导入 CSV",
    L"匯入 CSV",
    L"CSV 読込",
    L"가져오기",
    L"Importer",
    L"Importieren",
    L"Importar",
    L"Импорт"
};
inline constexpr Text folder {
    L"Open folder",
    L"打开文件夹",
    L"開啟資料夾",
    L"フォルダー",
    L"폴더 열기",
    L"Dossier",
    L"Ordner",
    L"Carpeta",
    L"Папка"
};
inline constexpr Text sourceDistance {
    L"CSV distance unit", L"CSV 原里程单位", L"CSV 原里程單位", L"CSV の距離単位", L"CSV 거리 단위",
    L"Unité de distance du CSV", L"Entfernungseinheit der CSV", L"Unidad de distancia del CSV", L"Единица расстояния в CSV"
};
inline constexpr Text kilometres {
    L"Kilometres", L"公里", L"公里", L"キロメートル", L"킬로미터", L"Kilomètres", L"Kilometer", L"Kilómetros", L"Километры"
};
inline constexpr Text miles {
    L"Miles", L"英里", L"英里", L"マイル", L"마일", L"Miles", L"Meilen", L"Millas", L"Мили"
};
inline constexpr Text mileHeading {
    L"Mileage (mi)", L"里程（英里）", L"里程（英里）", L"走行距離 (mi)", L"주행 거리 (mi)",
    L"Distance (mi)", L"Strecke (mi)", L"Distancia (mi)", L"Пробег (мили)"
};
inline constexpr Text mileCost {
    L" mi, Cost: ", L" 英里，费用：", L" 英里，費用：", L" mi、費用：", L" mi, 비용: ",
    L" mi, coût : ", L" mi, Kosten: ", L" mi, coste: ", L" мили, затраты: "
};
inline constexpr Text mileage {
    L"Mileage (km)",
    L"里程（公里）",
    L"里程（公里）",
    L"走行距離 (km)",
    L"주행 거리 (km)",
    L"Distance (km)",
    L"Strecke (km)",
    L"Distancia (km)",
    L"Пробег (км)"
};
inline constexpr Text amount {
    L"Amount (Yuan)",
    L"金额（元）",
    L"金額（元）",
    L"金額 (元)",
    L"금액 (위안)",
    L"Coût (CNY)",
    L"Kosten (CNY)",
    L"Importe (CNY)",
    L"Сумма (CNY)"
};
inline constexpr Text amountLabel {
    L"Amount", L"金额", L"金額", L"金額", L"금액", L"Coût", L"Kosten", L"Importe", L"Сумма"
};
inline constexpr Text fetching {
    L"Updating rates", L"正在获取汇率", L"正在取得匯率", L"為替レートを取得中", L"환율 업데이트 중",
    L"Mise à jour du taux", L"Kurs wird geladen", L"Actualizando el tipo de cambio", L"Загрузка курса"
};
inline constexpr Text unavailable {
    L"No rate available", L"暂无汇率", L"暫無匯率", L"レートなし", L"환율 없음",
    L"Taux indisponible", L"Kurs nicht verfügbar", L"Tipo de cambio no disponible", L"Курс недоступен"
};
inline constexpr Text builtIn {
    L"Built-in estimate", L"内置参考汇率", L"內建參考匯率", L"内蔵参考レート", L"내장 참고 환율",
    L"Taux intégré indicatif", L"Integrierter Richtkurs", L"Tipo orientativo integrado", L"Встроенный курс"
};
inline constexpr Text localDistance {
    L"Use local distance units", L"里程使用语言惯用单位", L"里程使用語言慣用單位", L"言語に合わせた距離単位", L"언어에 맞는 거리 단위",
    L"Unité de distance locale", L"Lokale Entfernungseinheit", L"Unidad de distancia local", L"Местные единицы расстояния"
};
inline constexpr Text localCurrency {
    L"Use local currency", L"金额使用语言惯用币种", L"金額使用語言慣用幣別", L"言語に合わせた通貨", L"언어에 맞는 통화",
    L"Devise locale", L"Lokale Währung", L"Moneda local", L"Местная валюта"
};
inline constexpr Text cached {
    L"Cached", L"缓存", L"快取", L"保存済み", L"저장됨", L"En cache", L"Gespeichert", L"Guardado", L"Сохранено"
};
inline constexpr Text theme {
    L"Theme", L"外观", L"外觀", L"テーマ", L"테마", L"Thème", L"Design", L"Tema", L"Тема"
};
inline constexpr Text automatic {
    L"System default", L"跟随系统", L"跟隨系統", L"システム設定", L"시스템 설정", L"Selon le système",
    L"Systemeinstellung", L"Según el sistema", L"Как в системе"
};
inline constexpr Text light {
    L"Light", L"日间模式", L"日間模式", L"ライト", L"라이트", L"Clair", L"Hell", L"Claro", L"Светлая"
};
inline constexpr Text dark {
    L"Dark", L"夜间模式", L"夜間模式", L"ダーク", L"다크", L"Sombre", L"Dunkel", L"Oscuro", L"Тёмная"
};
inline constexpr Text source {
    L"CSV currency", L"CSV 原币种", L"CSV 原幣別", L"CSV の通貨", L"CSV 통화", L"Devise du CSV",
    L"CSV-Währung", L"Moneda del CSV", L"Валюта CSV"
};
inline constexpr Text prompt {
    L"Import a CSV to calculate your average",
    L"导入 CSV 文件以计算平均费用",
    L"匯入 CSV 檔案以計算平均費用",
    L"CSV を読み込むと平均費用が表示されます",
    L"CSV 파일을 가져오면 평균 비용이 표시됩니다",
    L"Importez un CSV pour calculer le coût moyen",
    L"CSV importieren, um den Durchschnitt zu berechnen",
    L"Importe un CSV para calcular el coste medio",
    L"Импортируйте CSV для расчёта средних затрат"
};
inline constexpr Text one {
    L"%d record",
    L"%d 条记录",
    L"%d 筆資料",
    L"%d 件",
    L"%d건",
    L"%d entrée",
    L"%d Eintrag",
    L"%d registro",
    L"Записей: %d"
};
inline constexpr Text many {
    L"%d records",
    L"%d 条记录",
    L"%d 筆資料",
    L"%d 件",
    L"%d건",
    L"%d entrées",
    L"%d Einträge",
    L"%d registros",
    L"Записей: %d"
};
inline constexpr Text unit {
    L" Yuan/km",
    L" 元/公里",
    L" 元/公里",
    L" 元/km",
    L" 위안/km",
    L" CNY/km",
    L" CNY/km",
    L" CNY/km",
    L" CNY/км"
};
inline constexpr Text total {
    L" (Total: ",
    L" (总里程：",
    L" (總里程：",
    L" (総走行距離：",
    L" (총 거리: ",
    L" (Total : ",
    L" (Gesamt: ",
    L" (Total: ",
    L" (Всего: "
};
}
