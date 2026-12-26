// Included by fuel.cpp after the exact numeric and CSV parsers.
static bool PlausibleCsvRow(std::vector<std::wstring>& fields) {
	for (auto& field : fields)
		if (NormalizeRegionalField(field, L'.') != NumberStatus::Valid) return false;
	AnnotationResult a{}, b{};
	FuelRecord record;
	return ParseFuelRecord(fields, record, a, b);
}

struct CsvLine {
	size_t start, length;
	int number;
	std::wstring_view Text(std::wstring_view source) const { return source.substr(start, length); }
};

static CsvLine NextLine(std::wstring_view source, size_t& pos, int& number) {
	const auto start = pos;
	const auto end = source.find_first_of(L"\r\n", pos);
	pos = end == source.npos ? source.size() : end + 1;
	if (pos < source.size() && source[end] == L'\r' && source[pos] == L'\n') ++pos;
	return {start, (end == source.npos ? source.size() : end) - start, ++number};
}

struct CsvIssue {
	CsvLine line;
	const lang::Text* reason;
};

struct CsvResult {
	std::set<std::wstring> vehicles;
	CsvHeader header{};
	wchar_t delimiter{};
	bool uncertainDelimiter = false, uncertainPage = false, uncertainCurrency = false, askDuplicates = false;
	size_t duplicates = 0;
	std::vector<std::pair<int,int>> matches;
	std::wstring heading;
	std::wstring unresolved[2];
	std::vector<FuelRecord> records;
	size_t accepted = 0;
	std::vector<CsvIssue> issues;
	std::vector<CsvIssue> warnings;
	std::vector<CsvLine> samples;
	const lang::Text* fatal = nullptr;
	int fatalLine = 0;
	int repeated = 0;
	int informational = 0, rejected = 0, unclear = 0;
	std::wstring ambiguousDate;
	bool NeedsChoice() const { return !ambiguousDate.empty() || uncertainPage || uncertainCurrency || askDuplicates || uncertainDelimiter || !unresolved[0].empty() || !unresolved[1].empty(); }
	bool Ready() const { return !fatal && !NeedsChoice() && !records.empty(); }
};

struct CsvInput {
	std::wstring text;
	LANGID systemLanguage;
	std::wstring region;
	CsvOptions options;
	std::string bytes;
	UINT detectedPage = 0;
	bool encodingChoice = false;
};

struct CsvProgress {
	std::atomic<bool> cancelled{};
	std::atomic<int> percent{};
};

static std::wstring TransactionDay(std::wstring text,int order=0) {
	text=NormalizeCsvText(std::move(text));
	std::wstring clean;
	for (auto ch:text) {
		if (ch==L'日'||ch==L'일'||ch==0xfe0f||ch==0x20e3||ch==L' ') continue;
		clean+=(wcschr(L"/.年月년월",ch) ? L'-' : ch);
	}
	if (clean.size()==8 && clean.find(L'-')==clean.npos) { clean.insert(6,L"-"); clean.insert(4,L"-"); }
	if (clean.size()>10 || clean.find_first_not_of(L"0123456789-")!=clean.npos) return {};
	if(std::count(clean.begin(),clean.end(),L'-')!=2) return {};
	int y,m,d;
	if (swscanf_s(clean.c_str(),L"%d-%d-%d",&y,&m,&d)!=3) return {};
	if (d>=1000) {
		std::swap(y,d);
		if(order==2 || (!order && m>12 && d<=12)) std::swap(m,d);
		else if(!order && d>=1 && d<=12 && m>=1 && m<=12 && d!=m) return L"?";
	}
	using namespace std::chrono;
	if (y<1900 || y>9999 || m<1 || m>12 || d<1 || d>31 || !(year(y)/m/d).ok()) return {};
	WCHAR buf[16]; swprintf_s(buf,L"%04d-%02d-%02d",y,m,d);
	return buf;
}

static std::wstring TripClock(std::wstring text,int* offset=nullptr,bool* zoned=nullptr) {
	text=NormalizeCsvText(std::move(text));
	std::wstring clean;
	for(auto ch:text) if(ch!=0xfe0f && ch!=0x20e3 && !iswspace(ch) && ch!=0x202f && ch!=0xa0) clean+=ch;
	if(clean.empty()) return {};
	if(offset && zoned) {
		*offset=0; *zoned=false;
		if(clean.back()==L'z'){clean.pop_back();*zoned=true;}
		else if(auto pos=clean.find_last_of(L"+-");pos!=clean.npos && pos+1<clean.size() &&
			clean[pos+1]>=L'0' && clean[pos+1]<=L'9') {
			auto zone=clean.substr(pos+1);
			if(zone.size()==5 && zone[2]==L':') zone.erase(2,1);
			if(zone.size()!=4 || zone.find_first_not_of(L"0123456789")!=zone.npos) return {};
			int n=_wtoi(zone.c_str());
			if(n>1400 || n%100>=60) return {};
			*offset=(clean[pos]==L'-'?-1:1)*(n/100*60+n%100); *zoned=true; clean.resize(pos);
		}
	}
	int period=-1;
	for(auto token:{L"a.m.",L"p.m.",L"am",L"pm",L"上午",L"下午",L"午前",L"午後",L"오전",L"오후",
		L"matin",L"après-midi",L"vorm.",L"nachm.",L"vormittags",L"nachmittags",L"mañana",L"tarde",L"дополудня",L"послеполудня",L"утра",L"вечера",L"㏂",L"㏘"}) {
		bool pm=std::wstring_view(token)==L"pm" || std::wstring_view(token)==L"p.m." || std::wstring_view(token)==L"下午" ||
			std::wstring_view(token)==L"午後" || std::wstring_view(token)==L"오후" || std::wstring_view(token)==L"après-midi" ||
			std::wstring_view(token).starts_with(L"nach") || std::wstring_view(token)==L"tarde" || std::wstring_view(token)==L"послеполудня" ||
			std::wstring_view(token)==L"вечера" || std::wstring_view(token)==L"㏘";
		if(clean.starts_with(token)) clean.erase(0,wcslen(token));
		else if(clean.ends_with(token)) clean.resize(clean.size()-wcslen(token));
		else continue;
		period=pm; break;
	}
	std::wstring fraction;
	if(auto point=clean.find_first_of(L".,");point!=clean.npos) {
		fraction=clean.substr(point+1);clean.resize(point);
		if(fraction.empty() || fraction.size()>9 || fraction.find_first_not_of(L"0123456789")!=fraction.npos ||
			std::count(clean.begin(),clean.end(),L':')!=2) return {};
		while(!fraction.empty() && fraction.back()==L'0') fraction.pop_back();
	}
	if(clean.size()>8 || clean.find_first_not_of(L"0123456789:")!=clean.npos) return {};
	int parts[3]{};
	size_t start=0;
	for(int i=0;i<3;++i) {
		auto end=clean.find(L':',start);
		auto part=clean.substr(start,end-start);
		if(part.empty() || part.size()>2 || (i && part.size()!=2)) return {};
		parts[i]=_wtoi(part.c_str());
		if(parts[i]>(i?59:23)) return {};
		if(end==clean.npos) { if(!i) return {}; break; }
		if(i==2) return {};
		start=end+1;
	}
	if(period>=0) {
		if(!parts[0] || parts[0]>12) return {};
		parts[0]=parts[0]%12+12*period;
	}
	WCHAR buf[12]; swprintf_s(buf,L"%02d:%02d:%02d",parts[0],parts[1],parts[2]);
	return fraction.empty()?std::wstring(buf):buf+std::wstring(L".")+fraction;
}

static bool ReadStamp(FuelRecord& row,std::wstring date,std::wstring clock,int order) {
	date=NormalizeCsvText(std::move(date));
	auto sep=date.find_first_of(L"t ");
	if(sep!=date.npos && date.find(L':')!=date.npos) {
		if(!clock.empty()) return false;
		clock=date.substr(sep+1); date.resize(sep);
	}
	if(!date.empty()) {
		row.date=TransactionDay(date,order);
		if(row.date.empty()) return false;
	}
	int offset=0;
	if(!clock.empty()) {
		row.clock=TripClock(clock,&offset,&row.zoned);
		if(row.clock.empty()) return false;
	}
	row.stamp=row.date+L"T"+row.clock;
	if(row.zoned && row.date!=L"?") {
		if(row.date.empty()) return false;
		using namespace std::chrono;
		const auto day=year(_wtoi(row.date.c_str()))/_wtoi(row.date.c_str()+5)/_wtoi(row.date.c_str()+8);
		const auto instant=sys_days(day)+hours(_wtoi(row.clock.c_str()))+minutes(_wtoi(row.clock.c_str()+3)-offset);
		const auto midnight=floor<days>(instant);
		year_month_day utc(midnight);
		auto mins=duration_cast<minutes>(instant-midnight).count();
		WCHAR buf[32];swprintf_s(buf,L"%04d-%02u-%02uT%02d:%02d",int(utc.year()),unsigned(utc.month()),unsigned(utc.day()),int(mins/60),int(mins%60));
		row.stamp=buf+row.clock.substr(5);
	}
	return true;
}

struct CsvColumns {
	size_t startDate=SIZE_MAX;
	size_t distance = 0, money = 1, count = 2;
	size_t date=SIZE_MAX, vehicle=SIZE_MAX;
	size_t clock=SIZE_MAX, reset=SIZE_MAX;
	size_t unit=SIZE_MAX, currency=SIZE_MAX;
	std::vector<size_t> notes;
	bool NumericPair(const std::vector<std::wstring>& fields) const {
		if (fields.size()!=count) return false;
		for (auto index : {distance,money}) {
			const auto text=TrimLabel(fields[index]);
			if (text.empty() || !(iswdigit(text.front()) || (text.front()>=L'０' && text.front()<=L'９')
				|| EqualsLength(text))) return false;
		}
		return true;
	}
};

// Strip decorative icons only in headings. A currency-specific banknote still
// carries information when the caption has no explicit currency.
static std::wstring HeadingText(std::wstring field) {
	field = NormalizeCsvText(std::move(field));
	std::wstring plain, code;
	bool distance = false, money = false;
	for (size_t i=0; i<field.size(); ++i) {
		unsigned ch=field[i];
		if (ch>=0xd800 && ch<=0xdbff && i+1<field.size())
			ch=0x10000+((ch-0xd800)<<10)+(field[++i]-0xdc00);
		switch (ch) {
		case 0x1f697: case 0x1f698: case 0x1f6e3: case 0x1f4cf: case 0x1f3c1: case 0x1f6a9:
			distance=true; break;
		case 0x1f4b4: code=L"jpy"; money=true; break;
		case 0x1f4b5: code=L"usd"; money=true; break;
		case 0x1f4b6: code=L"eur"; money=true; break;
		case 0x1f4b7: code=L"gbp"; money=true; break;
		case 0x1f4b0: case 0x1f4b3: case 0x1f4b8: case 0x1fa99: case 0x1f9fe: case 0x1f4b2:
			money=true; break;
		case 0xfe0f: case 0xfe0e: case 0x200d: case 0xfeff: case 0x26fd: break;
		default:
			if (ch<0x10000) plain.push_back(static_cast<wchar_t>(ch));
		}
	}
	plain=std::wstring(TrimLabel(plain));
	if (plain.empty() || plain.front()==L'(' || plain.front()==L'[') {
		if (money && !distance) plain.insert(0,L"amount");
		if (distance && !money) plain.insert(0,L"mileage");
	}
	if (!code.empty() && plain==L"amount") plain+=L"("+code+L")";
	return plain;
}

static CsvHeader FindColumns(const std::vector<std::wstring>& fields, const CsvInput& input, CsvColumns& columns, bool* missing=nullptr) {
	if (fields.size()<2) return {};
	static const auto names=[] {
		std::vector<std::pair<std::wstring,bool>> labels;
		for (auto name : lang::mileage.translations)
			labels.emplace_back(HeaderName(NormalizeCsvText(name)),false);
		for (auto name : lang::amountLabel.translations) labels.emplace_back(NormalizeCsvText(name),true);
		for (auto name : {L"kilometerstand",L"주행거리"}) labels.emplace_back(name,false);
		for (auto name : {L"费用",L"費用",L"cost",L"montant",L"betrag",L"monto",L"coste"}) labels.emplace_back(name,true);
		return labels;
	}();
	size_t d=fields.size(), m=d;
	std::wstring distance, amount;
	bool duplicate=false;
	CsvColumns meta;
	for (size_t i=0;i<fields.size();++i) {
		const auto value=TrimLabel(fields[i]);
		if (value.empty() || value.size()>256 || iswdigit(value.front()) ||
			(value.front()>=L'０' && value.front()<=L'９')) continue;
		auto key=HeadingText(std::wstring(value));
		if(key==L"start date" || key==L"startdate" || key==L"开始日期" || key==L"開始日期" || key==L"起始日期" ||
			key==L"開始日" || key==L"시작일" || key==L"date de début" || key==L"startdatum" ||
			key==L"fecha de inicio" || key==L"дата начала" || value.starts_with(L"📅▶") || value.starts_with(L"🗓️▶")) {
			duplicate|=meta.startDate!=SIZE_MAX;meta.startDate=i;continue;
		}
		auto has=[&](std::initializer_list<LPCWSTR> words){for(auto word:words) if(key==word) return true; return false;};
		if(has({L"datetime",L"date time",L"date/time",L"timestamp",L"日期时间",L"日期時間",L"时间戳",L"時間戳",L"日時",L"일시",L"날짜시간",L"date et heure",L"datum und uhrzeit",L"fecha y hora",L"дата и время"}) || value.starts_with(L"📅🕒")) {
			duplicate|=meta.date!=SIZE_MAX;meta.date=i;continue;
		}
		if(has({L"unit",L"distance unit",L"mileage unit",L"单位",L"單位",L"里程单位",L"里程單位",L"単位",L"距離単位",L"단위",L"거리 단위",L"unité",L"einheit",L"unidad",L"единица"}) || value==L"📏") {
			duplicate|=meta.unit!=SIZE_MAX;meta.unit=i;continue;
		}
		if(has({L"currency",L"currency code",L"币种",L"幣別",L"幣種",L"貨幣",L"货币",L"通貨",L"통화",L"devise",L"währung",L"moneda",L"валюта"}) || value==L"💱") {
			duplicate|=meta.currency!=SIZE_MAX;meta.currency=i;continue;
		}
		if (has({L"date",L"transaction date",L"日期",L"交易日期",L"日付",L"날짜",L"일자",L"datum",L"fecha",L"дата"}) || (key.empty() && value.find_first_of(L"📅📆")!=value.npos && (value.starts_with(L"📅")||value.starts_with(L"📆")))) {
			duplicate|=meta.date!=SIZE_MAX; meta.date=i; continue;
		}
		if (has({L"vehicle",L"vehicle id",L"car",L"plate",L"车辆",L"車輛",L"车牌",L"車牌",L"车牌号",L"車両",L"車両番号",L"차량",L"차량번호",L"véhicule",L"vehicule",L"fahrzeug",L"vehículo",L"vehiculo",L"автомобиль",L"машина"}) || value.starts_with(L"🚙")) {
			duplicate|=meta.vehicle!=SIZE_MAX; meta.vehicle=i; continue;
		}
		if (has({L"note",L"notes",L"remark",L"remarks",L"comment",L"comments",L"status",L"备注",L"備註",L"说明",L"說明",L"備考",L"メモ",L"비고",L"메모",L"remarque",L"remarques",L"commentaire",L"notiz",L"bemerkung",L"nota",L"notas",L"observaciones",L"примечание",L"комментарий"}) || (key.empty() && value.starts_with(L"📝"))) {
			meta.notes.push_back(i); continue;
		}
		if(has({L"time",L"时间",L"時間",L"時刻",L"시간",L"heure",L"uhrzeit",L"zeit",L"hora",L"время"}) || value.starts_with(L"🕒") || value.starts_with(L"⏰")) {
			duplicate|=meta.clock!=SIZE_MAX; meta.clock=i; continue;
		}
		if(has({L"reset",L"odometer reset",L"重置",L"归零",L"重設",L"歸零",L"リセット",L"초기화",L"재설정",L"remise à zéro",L"réinitialisation",L"zurücksetzen",L"reinicio",L"сброс"}) || value.starts_with(L"🔄")) {
			duplicate|=meta.reset!=SIZE_MAX; meta.reset=i; continue;
		}
		if (key.empty()) continue;
		bool km=DistanceLabel(key)!=DistanceUnit::Unknown, cost=false;
		for (const auto& [label,isMoney] : names) {
			if (key.starts_with(label)) { (isMoney ? cost : km)=true; break; }
		}
		if (!cost && !km && key.size()<=32)
			cost=ExplicitCurrency(key,lang::Resolve(input.systemLanguage),input.region)!=nullptr;
		if (km) { duplicate |= d!=fields.size(); d=i; distance=key; }
		if (cost) { duplicate |= m!=fields.size(); m=i; amount=key; }
	}
	if (distance.empty() && amount.empty()) return {};
	if (duplicate || distance.empty() || amount.empty()) {
		if (missing) *missing=true;
		return {false,nullptr,false,true};
	}
	auto header=DetectHeader({distance,amount},input.systemLanguage,input.region);
	if (header.recognized) { meta.distance=d; meta.money=m; meta.count=fields.size(); columns=std::move(meta); }
	return header;
}

static wchar_t Directive(std::wstring_view text) {
	while (!text.empty() && (text.front()==L' ' || text.front()==L'　'||text.front()==0xfeff)) text.remove_prefix(1);
	while (!text.empty() && (text.back()==L' ' || text.back()==L'　')) text.remove_suffix(1);
	if (text.size()>=2 && text.front()==L'"' && text.back()==L'"') text=text.substr(1,text.size()-2);
	if (text.size()<4 || (text.front()!=L's' && text.front()!=L'S' && text.front()!=L'Ｓ' && text.front()!=L'ｓ')
		|| NormalizeCsvText(std::wstring(text.substr(0,3)))!=L"sep") return 0;
	text.remove_prefix(3);
	const auto length=EqualsLength(text);
	if (!length) return 0;
	text.remove_prefix(length);
	if (text.size()!=1 || std::find(std::begin(candidates),std::end(candidates),text.front())==std::end(candidates)) return 1;
	return text.front();
}

static wchar_t HeaderDelimiter(const CsvInput& input, std::wstring_view line) {
	CsvColumns columns;
	for (auto delimiter : candidates) {
		if (line.find(delimiter)==line.npos) continue;
		std::vector<std::wstring> fields;
		if (ParseCsvFields(std::wstring(line).c_str(),delimiter,fields,1024) &&
			FindColumns(fields,input,columns).recognized) return delimiter;
	}
	return 0;
}

static constexpr UINT csvPages[]={0,CP_UTF8,936,950,932,949,1252,1251};
static constexpr LPCWSTR pageNames[]={L"",L"UTF-8",L"GBK",L"Big5",L"Shift-JIS",L"CP949",L"Windows-1252",L"Windows-1251"};

static bool DecodeInput(CsvInput& input, CsvProgress& progress) {
	const auto& bytes=input.bytes;
	input.encodingChoice=false;
	input.detectedPage=input.options.page;
	if (bytes.empty()) return true;
	if (input.options.page || bytes.starts_with("\xEF\xBB\xBF") || bytes.starts_with("\xFF\xFE") ||
		bytes.starts_with("\xFE\xFF")) return DecodeCsvBytes(bytes,input.text,input.options.page);
	if (DecodeCsvBytes(bytes,input.text,CP_UTF8)) { input.detectedPage=CP_UTF8; return true; }
	// Legacy byte streams can have several valid interpretations. Prefer an
	// actual heading, but require confirmation when no unique header matches.
	int hits=0;
	for (auto page : csvPages) {
		if (progress.cancelled) return false;
		if (!page || page==CP_UTF8) continue;
		std::wstring decoded;
		if (!DecodeCsvBytes(bytes,decoded,page)) continue;
		size_t pos=0;
		int line=0;
		bool matched=false;
		while (pos<decoded.size() && line<16) {
			auto text=NextLine(decoded,pos,line).Text(decoded);
			if (TrimLabel(text).empty() || Directive(text)) continue;
			matched=HeaderDelimiter(input,text)!=0;
			break;
		}
		if (matched) ++hits;
		if (!input.detectedPage || (matched && hits==1)) {
			input.text=std::move(decoded);
			input.detectedPage=page;
		}
	}
	input.encodingChoice=hits!=1;
	return input.detectedPage!=0;
}

// A genuine multiline field has a matching closing quote and forms a valid
// two-column record. Do not let one stray quote consume the rest of a file.
static bool MultilineEnd(std::wstring_view text, const CsvLine& line, wchar_t delimiter,
	size_t& pos, int& number, size_t width) {
	size_t look = pos;
	int n = number;
	while (look < text.size()) {
		const auto next = NextLine(text, look, n);
		const auto tail = next.Text(text);
		if (tail.find(L'"') == tail.npos) continue;
		bool open = true;
		UpdateCsvQuoteState(std::wstring(tail).c_str(), open);
		if (open) return false;
		const std::wstring joined(text.substr(line.start, next.start + next.length - line.start));
		std::vector<std::wstring> fields;
		if (!ParseCsvFields(joined.c_str(), delimiter, fields, width) || fields.size() != width) return false;
		pos = look;
		number = n;
		return true;
	}
	return false;
}

static std::wstring OptionText(std::wstring text) {
	text=NormalizeCsvText(std::move(text));
	std::erase(text,wchar_t(0xfe0f));std::erase(text,wchar_t(0x20e3));
	return std::wstring(TrimLabel(text));
}

struct TripSettings {
	std::wstring start,end;
	std::map<std::wstring,std::wstring> vehicles;
	bool InRange(const std::wstring& day) const {return start.empty() || (day>=start && day<=end);}
	bool SetPeriod(std::wstring value) {
		value=OptionText(value);
		if(value.empty()) return true;
		auto pos=value.find(L"..");
		if(pos!=value.npos) {
			start=TransactionDay(std::wstring(TrimLabel(value.substr(0,pos))));
			end=TransactionDay(std::wstring(TrimLabel(value.substr(pos+2))));
			return start.size()==10 && end.size()==10 && start<=end;
		}
		if(value.size()==10) {
			start=end=TransactionDay(value);
			return start.size()==10;
		}
		if(value.size()!=4 && value.size()!=7) return false;
		const auto year=value.substr(0,4);
		if(year.find_first_not_of(L"0123456789")!=year.npos || year<L"1900") return false;
		if(value.size()==4) {start=year+L"-01-01";end=year+L"-12-31";return true;}
		if(value[4]!=L'-') return false;
		int first=0,last=0;
		if(value[5]==L'q' && value[6]>=L'1' && value[6]<=L'4') {
			last=(value[6]-L'0')*3;first=last-2;
		} else {
			if(value.find_first_not_of(L"0123456789",5)!=value.npos) return false;
			first=last=_wtoi(value.c_str()+5);
		}
		if(first<1 || last>12) return false;
		auto month=[](int m){return (m<10?L"0":L"")+std::to_wstring(m);};
		start=year+L"-"+month(first)+L"-01";
		const auto monthEnd=std::chrono::year(_wtoi(year.c_str()))/last/std::chrono::last;
		end=year+L"-"+month(last)+L"-"+std::to_wstring(unsigned(monthEnd.day()));
		return true;
	}
	bool SetAliases(std::wstring rules) {
		rules=OptionText(rules);
		for(size_t pos=0;pos<rules.size();) {
			auto endPos=rules.find_first_of(L";\r\n",pos);
			auto entry=TrimLabel(std::wstring_view(rules).substr(pos,endPos-pos));
			pos=endPos==rules.npos?rules.size():endPos+1;
			if(entry.empty()) continue;
			size_t split=0;
			while(split<entry.size() && !EqualsLength(entry.substr(split))) ++split;
			if(split==entry.size()) return false;
			std::wstring left(TrimLabel(entry.substr(0,split))),right(TrimLabel(entry.substr(split+EqualsLength(entry.substr(split)))));
			if(left.empty() || right.empty() || right.find(L'=')!=right.npos) return false;
			if(left!=right && !vehicles.emplace(left,right).second) return false;
		}
		for(auto& [name,dest]:vehicles) {
			std::set<std::wstring> visited{name};
			while(vehicles.contains(dest)) {
				if(!visited.insert(dest).second) return false;
				dest=vehicles.at(dest);
			}
		}
		return true;
	}
};

// Store only reusable preferences, never a previous file's filters or units.
static LPCWSTR csvSettingsKey=L"Software\\FuelCalc";
static bool SavePreferences(const CsvOptions& o,LPCWSTR key=csvSettingsKey) {
	auto data=OptionText(o.limit)+L"\n"+(o.restart?L"1":L"0")+L"\n"+o.aliases;
	return RegSetKeyValueW(HKEY_CURRENT_USER,key,L"CsvPreferences1",REG_SZ,data.c_str(),
		static_cast<DWORD>((data.size()+1)*sizeof(WCHAR)))==ERROR_SUCCESS;
}
static void LoadPreferences(CsvOptions& o,LPCWSTR key=csvSettingsKey) {
	std::wstring data(33000,L'\0');
	DWORD bytes=static_cast<DWORD>(data.size()*sizeof(WCHAR));
	if(RegGetValueW(HKEY_CURRENT_USER,key,L"CsvPreferences1",RRF_RT_REG_SZ,nullptr,data.data(),&bytes)!=ERROR_SUCCESS) return;
	data.resize(wcslen(data.c_str()));
	auto n=data.find(L'\n');
	if(n==data.npos || n>9 || n+2>=data.size() || data[n+2]!=L'\n' ||
		(data[n+1]!=L'0' && data[n+1]!=L'1')) return;
	auto limit=data.substr(0,n),aliases=data.substr(n+3);
	TripSettings settings;
	if(limit.find_first_not_of(L"0123456789")!=limit.npos || _wtoi(limit.c_str())<=0 || !settings.SetAliases(aliases)) return;
	o.limit=limit;o.restart=data[n+1]==L'1';o.aliases=std::move(aliases);
}

static std::chrono::sys_days TripDay(const std::wstring& iso) {
	using namespace std::chrono;
	return sys_days(year(_wtoi(iso.c_str()))/_wtoi(iso.c_str()+5)/_wtoi(iso.c_str()+8));
}
// A meter reading closes the preceding interval. Count (previous, current]
// so two adjacent periods never double-count a boundary day.
static bool AllocateDays(FuelRecord& record,const TripSettings& range) {
	if(record.startDate.empty() || record.startDate==record.date) return range.InRange(record.date);
	using namespace std::chrono;
	auto first=TripDay(record.startDate)+days{1},last=TripDay(record.date);
	record.totalDays=static_cast<int>((last-first).count()+1);
	if(!range.start.empty()) {
		first=(std::max)(first,TripDay(range.start));
		last=(std::min)(last,TripDay(range.end));
	}
	if(last<first) return false;
	record.includedDays=static_cast<int>((last-first).count()+1);
	if(record.includedDays==record.totalDays) return true;
	BigDecimal top,bottom,share;
	BigDecimal::ParseValue(std::to_wstring(record.includedDays),top);
	BigDecimal::ParseValue(std::to_wstring(record.totalDays),bottom);
	BigDecimal::Divide(top,bottom,share);
	for(auto cell:{&record.mileage,&record.amount}) {
		BigDecimal v,allocated;
		if(!BigDecimal::ParseValue(*cell,v) || !BigDecimal::Multiply(v,share,allocated)) {
			record.includedDays=-1;return false;
		}
		*cell=allocated.ToString();
	}
	return true;
}

static CsvResult ParseCsvInput(const CsvInput& input, CsvProgress* progress=nullptr) {
	CsvResult out;
	TripSettings settings;
	if(!settings.SetAliases(input.options.aliases)) {out.fatal=&lang::badAlias;return out;}
	if(!settings.SetPeriod(input.options.period)) {out.fatal=&lang::badPeriod;return out;}
	auto limit=OptionText(input.options.limit);
	BigDecimal threshold;
	if(limit.empty() || limit.size()>9 || limit.find_first_not_of(L"0123456789")!=limit.npos ||
		!BigDecimal::ParseValue(limit,threshold) || threshold.IsZero()) {out.fatal=&lang::limitKm;return out;}
	using Position=std::pair<std::wstring,int>;
	std::map<std::wstring,std::set<Position>> breaks;
	std::map<std::wstring,Position> previousPosition;
	const bool restart=input.options.odometer && input.options.restart;
	out.uncertainPage=input.encodingChoice;
	const auto defaults = fx::LocalUnits(lang::Resolve(input.systemLanguage), input.region);
	out.header = {false, defaults.currency, defaults.miles};
	const std::wstring_view source(input.text);
	size_t pos=0;
	int number=0;
	CsvColumns columns;
	std::vector<CsvLine> lines;
	CsvDecimals decimals;
	bool first=true;
	while (pos<source.size()) {
		if (progress) {
			if (progress->cancelled) return {};
			progress->percent=static_cast<int>(pos*85ull/source.size());
		}
		auto line=NextLine(source,pos,number);
		auto raw=line.Text(source);
		if (raw.starts_with(L"\ufeff")) raw.remove_prefix(1);
		if (TrimLabel(raw).empty()) continue;
		const auto directive=Directive(raw);
		if (directive) {
			if (directive==1 || (out.delimiter && directive!=out.delimiter) ||
				(input.options.delimiter && directive!=input.options.delimiter)) {
				out.fatal=directive==1 ? &lang::csvSepError : &lang::csvHeaderDelimiter;
				out.fatalLine=number;
				return out;
			}
			out.delimiter=directive;
			continue;
		}
		if (first) {
			first=false;
			if (!out.delimiter) out.delimiter=input.options.delimiter;
			if (!out.delimiter) out.delimiter=HeaderDelimiter(input,raw);
			if (!out.delimiter) out.delimiter=DetectCsvDelimiter(source.substr(line.start),&out.uncertainDelimiter);
		}
		std::wstring row(raw);
		std::vector<std::wstring> fields;
		const bool split=ParseCsvFields(row.c_str(),out.delimiter,fields,1024);
		// A note or currency code in an ignored column is not a new header.
		const bool unitRow=split && fields.size()==columns.count && (columns.currency!=SIZE_MAX || columns.unit!=SIZE_MAX) &&
			!fields[columns.distance].empty() && (iswdigit(fields[columns.distance][0]) || fields[columns.distance][0]>=L'０' && fields[columns.distance][0]<=L'９' || EqualsLength(fields[columns.distance]));
		if (split && fields.size()>=2 && !unitRow && !columns.NumericPair(fields)) {
			bool missing=false;
			auto header=FindColumns(fields,input,columns,&missing);
			if (header.invalid) {
				out.fatal=missing ? &lang::csvMapping : &lang::badHeader; out.fatalLine=number; return out;
			}
			if (header.recognized) {
				if (header.ambiguousSymbol) {
					if (input.options.currency) header.currency=input.options.currency;
					else out.uncertainCurrency=true;
				}
				if (out.header.recognized || !out.records.empty()) {
					if (header.miles!=out.header.miles || wcscmp(header.currency,out.header.currency)) {
						out.fatal=&lang::csvConflict; out.fatalLine=number; return out;
					}
					++out.repeated;
					for (int i=0;i<2;++i)
						if (out.header.decimal[i]!=header.decimal[i]) out.header.decimal[i]=0;
				} else out.header=header;
				if (out.heading.empty() || header.ambiguousSymbol) out.heading=raw.substr(0,250);
				continue;
			}
		}
		if (!split || fields.size()!=columns.count) {
			if(restart) {out.fatal=&lang::csvWidth;out.fatalLine=line.number;return out;}
			if (out.header.recognized && split && fields.size()==1 && columns.count==2) {
				for (auto other:candidates) {
					std::vector<std::wstring> alt;
					if (other!=out.delimiter && raw.find(other)!=raw.npos &&
						ParseCsvFields(row.c_str(),other,alt) && alt.size()==2 && PlausibleCsvRow(alt)) {
						out.fatal=&lang::csvHeaderDelimiter; out.fatalLine=number; return out;
					}
				}
			}
			if (HeaderDelimiter(input,raw)) {
				out.fatal=&lang::csvHeaderDelimiter; out.fatalLine=number; return out;
			}
			bool open=false;
			UpdateCsvQuoteState(row.c_str(),open);
			if (open && MultilineEnd(source,line,out.delimiter,pos,number,columns.count))
				line.length=pos-line.start;
			out.issues.push_back({line, (!split && row.find(L'"')!=row.npos) ? &lang::csvQuotes : (out.header.recognized ? &lang::csvWidth : &lang::csvColumns)});
			continue;
		}
		bool reject=false;
		for (auto idx:columns.notes) {
			const auto& note=fields[idx];
			if (ClassifyAnnotation(note)==AnnotationResult::Reject || note.find(L"❌")!=note.npos ||
				note.find(L"🚫")!=note.npos || note.find(L"❎")!=note.npos) reject=true;
		}
		if (reject && !restart) { ++out.rejected; out.issues.push_back({line,&lang::csvRejected}); continue; }
		FuelRecord parsed;
		if (columns.vehicle!=SIZE_MAX) {
			parsed.sourceVehicle=fields[columns.vehicle];
			parsed.vehicle=OptionText(parsed.sourceVehicle);
			if(settings.vehicles.contains(parsed.vehicle)) parsed.vehicle=settings.vehicles.at(parsed.vehicle);
			if (TrimLabel(parsed.vehicle).empty()) {out.fatal=&lang::csvMeta; out.fatalLine=number; return out;}
		}
		parsed.line=line.number;
		out.vehicles.insert(parsed.vehicle);
		if(!input.options.selected.empty() && !input.options.selected.contains(parsed.vehicle)) continue;
		if((columns.date!=SIZE_MAX && fields[columns.date].empty()) || (columns.clock!=SIZE_MAX && fields[columns.clock].empty()) ||
			!ReadStamp(parsed,columns.date==SIZE_MAX?L"":fields[columns.date],columns.clock==SIZE_MAX?L"":fields[columns.clock],input.options.dateOrder)) {
			out.fatal=columns.clock==SIZE_MAX?&lang::csvMeta:&lang::metaInvalid;out.fatalLine=number;return out;
		}
		if(parsed.date==L"?"){out.ambiguousDate=fields[columns.date];return out;}
		if(!input.options.odometer && columns.startDate!=SIZE_MAX && !fields[columns.startDate].empty()) {
			parsed.startDate=TransactionDay(fields[columns.startDate],input.options.dateOrder);
			if(parsed.startDate==L"?"){out.ambiguousDate=fields[columns.startDate];return out;}
			if(parsed.startDate.empty() || parsed.startDate>parsed.date) {out.fatal=&lang::badPeriod;out.fatalLine=number;return out;}
		}
		if(!settings.start.empty() && parsed.date.empty()){out.fatal=&lang::badPeriod;out.fatalLine=number;return out;}
		auto markGap=[&]{
			if(restart) breaks[parsed.vehicle].emplace(parsed.date.empty()?L"":parsed.stamp,number);
		};
		if(reject) {markGap();++out.rejected;out.issues.push_back({line,&lang::csvRejected});continue;}
		if(columns.unit!=SIZE_MAX) {
			auto unit=DistanceLabel(NormalizeCsvText(fields[columns.unit]));
			if(unit==DistanceUnit::Unknown){out.fatal=&lang::badHeader;out.fatalLine=number;return out;}
			parsed.explicitUnit=true;parsed.miles=unit==DistanceUnit::Miles;
		}
		if(columns.currency!=SIZE_MAX) {
			auto code=NormalizeCsvText(fields[columns.currency]);
			if(code==L"💵") code=L"usd";
			if(code==L"💴") code=L"jpy";
			if(code==L"💶") code=L"eur";
			if(code==L"💷") code=L"gbp";
			auto currency=ExplicitCurrency(code,lang::Resolve(input.systemLanguage),input.region);
			if(!currency || code==L"$" || code==L"¥" || code==L"￥"){out.fatal=&lang::badHeader;out.fatalLine=number;return out;}
			parsed.currency=currency;
		}
		if(columns.reset!=SIZE_MAX) {
			auto mark=NormalizeCsvText(fields[columns.reset]);
			std::erase(mark,wchar_t(0xfe0f)); std::erase(mark,wchar_t(0x20e3));
			static const std::set<std::wstring> yes={L"1",L"true",L"yes",L"reset",L"是",L"重置",L"归零",L"重設",L"歸零",L"はい",L"リセット",L"예",L"초기화",L"oui",L"ja",L"sí",L"si",L"да",L"сброс",L"🔄",L"✅"};
			static const std::set<std::wstring> no={L"",L"0",L"no",L"false",L"否",L"いいえ",L"아니요",L"non",L"nein",L"нет",L"❌"};
			parsed.reset=yes.contains(mark);
			if(!parsed.reset && !no.contains(mark)){out.fatal=&lang::metaInvalid;out.fatalLine=number;return out;}
		}
		if (columns.distance!=0 || columns.money!=1 || fields.size()!=2) {
			auto distance=std::move(fields[columns.distance]), amount=std::move(fields[columns.money]);
			fields.resize(2);
			fields[0]=std::move(distance);
			fields[1]=std::move(amount);
		}
		const bool blank=input.options.odometer && fields[1].empty();
		if (blank) fields[1]=L"0";
		AnnotationResult a{}, b{};
		int badColumn = 0;
		if (!decimals.Parse(fields, out.records.size(), parsed, a, b, input.options, &badColumn)) {
			const lang::Text* reason = badColumn ? &lang::csvBadMoney : &lang::csvBadKm;
			if (a == AnnotationResult::Reject || b == AnnotationResult::Reject) {
				++out.rejected; reason = &lang::csvRejected;
			} else if (a == AnnotationResult::Unclear || b == AnnotationResult::Unclear) {
				++out.unclear; reason = &lang::csvUnclear;
			}
			out.issues.push_back({line, reason});
			markGap();
			continue;
		}
		if (!IsCsvRecordCountSupported(static_cast<int>(out.records.size()))) {
			out.fatal = &lang::tooMany;
			out.fatalLine = number;
			break;
		}
		if (a == AnnotationResult::Informational || b == AnnotationResult::Informational) ++out.informational;
		if (blank) parsed.amount.clear();
		lines.push_back(line);
		out.records.push_back(std::move(parsed));
	}

	if (!out.fatal) decimals.Resolve(out.records, out.header, [&](int col, const std::wstring& example) {
		out.unresolved[col] = example;
		return L'.'; // Preview only. Ready() requires every ambiguity to be resolved.
	});
	if (out.fatal) return out;
	std::map<std::tuple<std::wstring,std::wstring,std::wstring,std::wstring,std::wstring,bool>,int> seen;
	std::map<std::wstring,BigDecimal> readings;
	std::map<std::wstring,std::wstring> priorDate;
	std::map<std::wstring,bool> lastMiles;
	std::map<std::pair<std::wstring,std::wstring>,BigDecimal> dailyKm;
	std::set<std::pair<std::wstring,std::wstring>> warnedDays;
	BigDecimal factor;
	BigDecimal::ParseValue(L"1.609344",factor);
	if(input.options.odometer && !restart) for(auto& issue:out.issues) out.warnings.push_back({issue.line,&lang::gap});
	if(!out.records.empty() && out.records.front().explicitUnit)
		out.header.miles=std::all_of(out.records.begin(),out.records.end(),[](const auto& r){return r.miles;});
	for(size_t j=0;j<out.records.size();++j) {
		auto& r=out.records[j];
		if(r.explicitUnit!=out.records.front().explicitUnit || r.currency.empty()!=out.records.front().currency.empty()){
			out.fatal=&lang::csvConflict;out.fatalLine=lines[j].number;return out;
		}
		if(!r.explicitUnit) r.miles=out.header.miles;
	}
	if(!out.records.empty() && !out.records.front().currency.empty())
		for(auto code:fx::codes) if(out.records.front().currency==code) out.header.currency=code;
	if (input.options.odometer && !out.records.empty()) {
		std::vector<size_t> order(lines.size());
		std::iota(order.begin(),order.end(),0);
		for (size_t j=0;j<lines.size();++j)
			if (out.records[j].date.empty()!=out.records.front().date.empty() || out.records[j].vehicle.empty()!=out.records.front().vehicle.empty()) {
				out.fatal=&lang::csvMeta; out.fatalLine=lines[j].number; return out;
			}
		for(size_t j=0;j<lines.size();++j) if(out.records[j].clock.empty()!=out.records.front().clock.empty() || out.records[j].zoned!=out.records.front().zoned) {
			out.fatal=&lang::metaInvalid;out.fatalLine=lines[j].number;return out;
		}
		if(!out.records.front().date.empty()) std::stable_sort(order.begin(),order.end(),[&](size_t a,size_t b){
			const auto& x=out.records[a];const auto& y=out.records[b];
			return x.stamp<y.stamp;
		});
		auto old=std::move(out.records); auto oldLines=std::move(lines);
		out.records.clear(); lines.clear();
		for(auto j:order){out.records.push_back(std::move(old[j])); lines.push_back(oldLines[j]);}
	}
	size_t used=0;
	for (size_t i=0;i<out.records.size();++i) {
		if (progress) {
			if (progress->cancelled) return {};
			progress->percent=85+static_cast<int>(i*15ull/out.records.size());
		}
		auto& record=out.records[i];
		record.sourceReading=record.mileage;
		record.sourceAmount=record.amount;
		const auto [where,unique]=seen.try_emplace(std::make_tuple(record.vehicle,record.startDate+L"/"+record.stamp,record.currency,record.mileage+(record.miles?L"mi":L"km"),record.amount,record.reset),lines[i].number);
		if (!unique) {
			out.matches.emplace_back(lines[i].number,where->second);
			++out.duplicates;
			if (input.options.duplicates==2) continue;
			if (!input.options.duplicates) out.askDuplicates=true;
		}
		if (input.options.odometer) {
			auto [entry,firstReading]=readings.try_emplace(record.vehicle);
			auto& previous=entry->second;
			bool baseline=!firstReading && !record.reset;
			if(restart) {
				Position here{record.date.empty()?L"":record.stamp,record.line};
				auto& points=breaks[record.vehicle];
				auto it=points.upper_bound(previousPosition[record.vehicle]);
				if(baseline && it!=points.end() && *it<here) {
					baseline=false;
					if(settings.InRange(record.date)) out.warnings.push_back({lines[i],&lang::rebase});
				}
				previousPosition[record.vehicle]=std::move(here);
			}
			if(baseline && lastMiles[record.vehicle]!=record.miles){out.fatal=&lang::csvConflict;out.fatalLine=lines[i].number;return out;}
			lastMiles[record.vehicle]=record.miles;
			if (baseline && record.amount.empty()) {out.fatal=&lang::csvBadMoney; out.fatalLine=lines[i].number; return out;}
			BigDecimal current,delta;
			if (!BigDecimal::ParseValue(record.mileage,current) ||
				(baseline && (!current.CanAddWithinCalculationLimit(previous,kMaxCalculationDigits) ||
				!BigDecimal::Add(current,previous,delta,true) || delta.IsZero() || delta.IsNegative()))) {
				out.fatal=&lang::csvReadingError; out.fatalLine=lines[i].number; return out;
			}
			previous=std::move(current);
			record.startDate=priorDate[record.vehicle];
			priorDate[record.vehicle]=record.date;
			if (!baseline) { baseline=true; continue; }
			record.mileage=delta.ToString();
		}
		if(input.options.prorate) {
			if(record.startDate>record.date) {out.fatal=&lang::badPeriod;out.fatalLine=record.line;return out;}
			if(!AllocateDays(record,settings)) {
				if(record.includedDays<0){out.fatal=&lang::resources;out.fatalLine=record.line;return out;}
				continue;
			}
		} else if(!settings.InRange(record.date)) continue;
		BigDecimal distance,km;
		if(!BigDecimal::ParseValue(record.mileage,distance) || (record.miles && !BigDecimal::Multiply(distance,factor,km))){
			out.fatal=&lang::badHeader; out.fatalLine=lines[i].number;return out;
		}
		if(!record.miles) km=distance;
		if(record.explicitUnit && !out.header.miles) record.mileage=km.ToString();
		auto& prior=dailyKm[{record.vehicle,record.date}];
		BigDecimal sum,over;
		if(record.date.empty()) prior=BigDecimal{};
		if(prior.CanAddWithinCalculationLimit(km,kMaxCalculationDigits) && BigDecimal::Add(prior,km,sum)) {
			if(sum.CanAddWithinCalculationLimit(threshold,kMaxCalculationDigits) && BigDecimal::Add(sum,threshold,over,true) && !over.IsNegative() &&
				(record.date.empty() || warnedDays.emplace(record.vehicle,record.date).second))
				out.warnings.push_back({lines[i],&lang::longTrip});
			prior=std::move(sum);
		}
		if (out.samples.size()<6) out.samples.push_back(lines[i]);
		if (used!=i) out.records[used]=std::move(record);
		++used;
	}
	if (!used && (!settings.start.empty() || !input.options.selected.empty())) out.fatal=&lang::noMatches;
	else if (input.options.odometer && !used) out.fatal=&lang::csvReadingError;
	out.records.resize(used);
	out.accepted=used;
	return out;
}

// The worker owns the parse until its future is collected. The modal loop
// keeps painting and accepts cancellation without pumping commands on the owner.
struct CsvJob {
	CsvInput& input;
	CsvProgress progress;
	std::future<CsvResult> task;
	CsvResult Parse() {
		CsvResult result;
		if (!DecodeInput(input,progress)) {
			result.fatal=&lang::encoding;
			result.uncertainPage=true;
			return result;
		}
		if (input.text.find(L'\0')!=input.text.npos) { result.fatal=&lang::nulls; return result; }
		return ParseCsvInput(input,&progress);
	}
	static INT_PTR CALLBACK Proc(HWND dlg,UINT msg,WPARAM w,LPARAM l) {
		if (msg==WM_INITDIALOG) {
			SetWindowLongPtrW(dlg,DWLP_USER,l);
			SetWindowTextW(dlg,lang::csvParsing());
			RECT r{};
			GetClientRect(dlg,&r);
			auto bar=CreateWindowExW(0,PROGRESS_CLASSW,nullptr,WS_CHILD|WS_VISIBLE,
				12,12,r.right-24,18,dlg,reinterpret_cast<HMENU>(10),GetModuleHandle(nullptr),nullptr);
			SendMessage(bar,PBM_SETRANGE,0,MAKELPARAM(0,100));
			auto cancel=CreateWindowExW(0,L"BUTTON",lang::csvCancel(),WS_CHILD|WS_VISIBLE|WS_TABSTOP,
				r.right/2-65,39,130,28,dlg,reinterpret_cast<HMENU>(IDCANCEL),GetModuleHandle(nullptr),nullptr);
			SendMessage(cancel,WM_SETFONT,SendMessage(dlg,WM_GETFONT,0,0),TRUE);
			if (!SetTimer(dlg,1,50,nullptr)) EndDialog(dlg,IDCANCEL);
			return TRUE;
		}
		auto job=reinterpret_cast<CsvJob*>(GetWindowLongPtrW(dlg,DWLP_USER));
		if (!job) return FALSE;
		if (msg==WM_CLOSE || (msg==WM_COMMAND && LOWORD(w)==IDCANCEL)) {
			job->progress.cancelled=true;
			EnableWindow(GetDlgItem(dlg,IDCANCEL),FALSE);
			return TRUE;
		}
		if (msg==WM_TIMER) {
			SendDlgItemMessageW(dlg,10,PBM_SETPOS,job->progress.percent.load(),0);
			if (job->task.wait_for(std::chrono::milliseconds(0))==std::future_status::ready)
				EndDialog(dlg,job->progress.cancelled ? IDCANCEL : IDOK);
			return TRUE;
		}
		return FALSE;
	}
	bool Run(HWND owner,CsvResult& result) {
		if (input.bytes.size()+input.text.size()<32768) { result=Parse(); return true; }
		try {
			task=std::async(std::launch::async,[this]{return Parse();});
			if (task.wait_for(std::chrono::milliseconds(100))!=std::future_status::ready) {
				struct alignas(DWORD) ProgressLayout {
					DLGTEMPLATE dialog{};
					WORD menu{},cls{},title{},points=9;
					WCHAR font[16]=L"Segoe UI";
				} layout;
				layout.dialog.style=WS_POPUP|WS_CAPTION|WS_SYSMENU|DS_MODALFRAME|DS_CENTER|DS_SETFONT;
				layout.dialog.cx=220;
				layout.dialog.cy=65;
				if (DialogBoxIndirectParamW(GetModuleHandle(nullptr),&layout.dialog,owner,Proc,reinterpret_cast<LPARAM>(this))!=IDOK) {
					progress.cancelled=true;
					task.wait();
					return false;
				}
			}
			result=task.get();
			return true;
		} catch (const std::system_error&) {
			MessageBox(owner,lang::memory(),lang::error(),MB_ICONERROR);
			return false;
		}
	}
};

static std::wstring CsvPreview(const CsvInput& input, const CsvResult& result) {
	std::wstring text;
	if (!result.heading.empty()) text+=result.heading+L"\r\n";
	if (input.detectedPage) {
		for (size_t i=1;i<_countof(csvPages);++i)
			if (input.detectedPage==csvPages[i]) text+=std::wstring(pageNames[i])+L"   ";
	}
	if (result.header.currency) text+=std::wstring(result.header.miles ? L"mi   " : L"km   ")+result.header.currency;
	text+=L"\r\n";
	if(!result.ambiguousDate.empty()) return text+lang::dayOrder()+L" ?  "+result.ambiguousDate+L"\r\nDD/MM/YYYY → "+TransactionDay(result.ambiguousDate,1)+L"\r\nMM/DD/YYYY → "+TransactionDay(result.ambiguousDate,2);
	if (input.options.odometer) text+=std::wstring(lang::csvStart())+L"\r\n";
	if (!input.options.period.empty()) text+=std::wstring(lang::period())+L"  "+input.options.period+L"\r\n";
	if(input.options.prorate) text+=std::wstring(L"≈ ")+lang::estimateDays()+L"\r\n";
	if (!result.warnings.empty()) {
		const auto& alert=result.warnings.front();
		text+=L"#"+std::to_wstring(alert.line.number)+L"  ";
		text+=alert.reason==&lang::longTrip?std::wstring(lang::alertReached())+L" ≥ "+input.options.limit+L" km":(*alert.reason)();
		text+=L"\r\n";
	}
	if (result.duplicates) {
		text+=std::wstring(lang::csvDup())+L"  "+std::to_wstring(result.duplicates);
		for (size_t i=0;i<result.matches.size();++i) {
			const auto [row,first]=result.matches[i];
			if (i%4==0) text+=L"\r\n";
			text+=L"   #"+std::to_wstring(row)+L" = #"+std::to_wstring(first);
		}
		text+=L"\r\n";
	}
	if (result.fatal) {
		if (result.fatalLine) text+=L"#"+std::to_wstring(result.fatalLine)+L"  ";
		return text+(*result.fatal)();
	}
	if (result.NeedsChoice()) text += std::wstring(lang::csvChoose()) + L"\r\n";
	for (int i=0; i<2; ++i) {
		if (result.unresolved[i].empty()) continue;
		auto point = result.unresolved[i], comma = point;
		NormalizeRegionalField(point, L'.');
		NormalizeRegionalField(comma, L',');
		text += std::wstring(i ? lang::csvCost() : lang::csvDistance()) + L"   " + result.unresolved[i] +
			L"  →  " + point + L"   /   " + comma + L"\r\n";
	}
	text += std::wstring(lang::csvRows()) + L"  " + std::to_wstring(result.records.size()) +
		L"     " + lang::csvErrors() + L"  " + std::to_wstring(result.issues.size()) + L"\r\n";
	auto previewValue=[](const std::wstring& value) {
		BigDecimal number;
		return (value.find(L'@')!=value.npos && BigDecimal::ParseValue(value,number)?number.ExactValue():value).substr(0,100);
	};
	for (size_t i=0; i<result.samples.size(); ++i) {
		const auto& sample = result.samples[i];
		text += L"#" + std::to_wstring(sample.number) + L"  " + std::wstring(sample.Text(input.text).substr(0,140)) +
			L"   →   " + (result.records[i].vehicle.empty()?L"":result.records[i].vehicle+L"   ") +
			previewValue(result.records[i].mileage) + (result.header.miles?L" mi":L" km") +
			L"  |  " + previewValue(result.records[i].amount) + L" " + result.records[i].currency +
			(input.options.prorate?L"   ["+std::to_wstring(result.records[i].includedDays)+L"/"+std::to_wstring(result.records[i].totalDays)+L"]":L"")+L"\r\n";
	}
	if (!result.issues.empty()) {
		const auto& issue = result.issues.front();
		text += L"#" + std::to_wstring(issue.line.number) + L"  " + (*issue.reason)() +
			L"   " + std::wstring(issue.line.Text(input.text).substr(0,140));
	}
	return text;
}

// Use a native modal dialog so Tab, Enter, Esc and the window close button
// work in the same way as in the system file picker.
struct CsvReview {
	CsvInput& input;
	CsvResult& result;
	bool details;
	size_t page = 0;
	static constexpr size_t pageSize = 50;
	static constexpr int previewId = 110;
	static constexpr int previousId = 111, nextId = 112;
	LPCWSTR reportTitle=nullptr;
	std::vector<std::wstring> report;
	bool filling=false,selectionChanged=false;
	std::vector<std::wstring> vehicles;
	void FillVehicles(HWND dlg) {
		auto list=GetDlgItem(dlg,140);
		filling=true;
		SendMessage(list,WM_SETREDRAW,FALSE,0);
		ListView_DeleteAllItems(list);
		vehicles.assign(result.vehicles.begin(),result.vehicles.end());
		for(size_t i=0;i<vehicles.size();++i) {
			LVITEMW item{};
			item.mask=LVIF_TEXT;item.iItem=static_cast<int>(i);
			auto name=vehicles[i].empty()?std::wstring(L"—"):vehicles[i];
			item.pszText=name.data();
			ListView_InsertItem(list,&item);
			const bool checked=input.options.selected.empty() || input.options.selected.contains(vehicles[i]);
			ListView_SetCheckState(list,item.iItem,checked);
		}
		SendMessage(list,WM_SETREDRAW,TRUE,0);
		InvalidateRect(list,nullptr,TRUE);
		filling=false;
		selectionChanged=false;
	}
	size_t Count() const { return reportTitle ? report.size() : result.issues.size()+result.warnings.size(); }

	std::wstring Details() const {
		if(reportTitle) {
			std::wstring text;
			for(size_t i=page*pageSize;i<(std::min)(Count(),(page+1)*pageSize);++i)
				text+=report[i]+L"\r\n\r\n";
			return text;
		}
		WCHAR summary[1024]{};
		const auto count = static_cast<int>(result.issues.size());
		if (!result.accepted)
			swprintf_s(summary, lang::noRows(), count, result.rejected, result.unclear);
		else
			swprintf_s(summary, lang::summary(), static_cast<int>(result.accepted), result.informational,
				count, result.rejected, result.unclear);
		std::wstring text = lang::FormatNumbers(summary) + L"\r\n\r\n";
		const size_t end = (std::min)(Count(), (page+1)*pageSize);
		for (size_t i = page*pageSize; i<end; ++i) {
			const auto& error = i<result.warnings.size()?result.warnings[i]:result.issues[i-result.warnings.size()];
			text += L"#" + std::to_wstring(error.line.number) + L"  ";
			if(error.reason==&lang::longTrip) text+=std::wstring(lang::alertReached())+L" ≥ "+OptionText(input.options.limit)+L" km";
			else text+=(*error.reason)();
			text+=L"\r\n";
			text += error.line.Text(input.text);
			text += L"\r\n\r\n";
		}
		return text;
	}

	void Refresh(HWND dlg) {
		if (details) {
			SetDlgItemTextW(dlg,previewId,Details().c_str());
			EnableWindow(GetDlgItem(dlg,previousId),page>0);
			EnableWindow(GetDlgItem(dlg,nextId),(page+1)*pageSize<Count());
			SetDlgItemTextW(dlg,113,(std::to_wstring(page+1)+L" / "+std::to_wstring((std::max)(size_t{1},(Count()+pageSize-1)/pageSize))).c_str());
			return;
		}
		const LPCWSTR labels[] = {lang::csvSeparator(),lang::csvDistance(),lang::csvCost()};
		for (int i=0; i<3; ++i) {
			const bool missing = i ? !result.unresolved[i-1].empty() : result.uncertainDelimiter;
			SetDlgItemTextW(dlg,90+i,(std::wstring(labels[i]) + (missing ? L"  ?" : L"")).c_str());
		}
		const LPCWSTR more[]={lang::csvPage(),lang::source(),lang::csvDup()};
		const bool missing[]={result.uncertainPage,result.uncertainCurrency,result.askDuplicates};
		for (int i=0;i<3;++i)
			SetDlgItemTextW(dlg,93+i,(std::wstring(more[i])+(missing[i]?L"  ?":L"")).c_str());
		SetDlgItemTextW(dlg,109,(std::wstring(lang::dayOrder())+(result.ambiguousDate.empty()?L"":L" ?")).c_str());
		EnableWindow(GetDlgItem(dlg,104),result.uncertainCurrency || input.options.currency);
		EnableWindow(GetDlgItem(dlg,123),input.options.odometer);
		FillVehicles(dlg);
		SetDlgItemTextW(dlg,previewId,CsvPreview(input,result).c_str());
		EnableWindow(GetDlgItem(dlg,IDOK),result.Ready());
	}

	void Init(HWND dlg) {
		SetWindowTextW(dlg,reportTitle ? reportTitle : details ? lang::csvErrors() : lang::csvFormats());
		RECT client{};
		GetClientRect(dlg,&client);
		const int w = client.right, h = client.bottom;
		const auto add = [&](LPCWSTR cls, LPCWSTR label, DWORD style, int id, int x, int y, int width, int height) {
			const int units=details?385:495;
			if(!details && y==340) y=450;
			auto hwnd = CreateWindowExW(id == previewId || (id>=120 && id<=122) ? WS_EX_CLIENTEDGE : 0,cls,label,
				WS_CHILD|WS_VISIBLE|style, MulDiv(x,w,details?660:874),MulDiv(y,h,units),MulDiv(width,w,details?660:874),MulDiv(height,h,units),
				dlg,reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)),GetModuleHandle(nullptr),nullptr);
			SendMessage(hwnd,WM_SETFONT,SendMessage(dlg,WM_GETFONT,0,0),TRUE);
			return hwnd;
		};
		if (!details) {
			const LPCWSTR separators[] = {lang::csvAuto(),L",   (U+002C)",L";   (U+003B)",L"Tab",L"，  (U+FF0C)",L"；  (U+FF1B)"};
			const LPCWSTR formats[] = {lang::csvAuto(),lang::csvDot(),lang::csvComma(),L"1,234.56",L"1.234,56",L"1 234,56",L"1’234.56",L"1,2345.67",L"12,34,567.89"};
			for (int i=0; i<3; ++i) {
				add(L"STATIC",L"",SS_LEFT,90+i,14+214*i,12,204,23);
				auto box = add(L"COMBOBOX",L"",CBS_DROPDOWNLIST|WS_TABSTOP|WS_VSCROLL,100+i,14+214*i,36,204,250);
				const auto items = i ? formats : separators;
				const size_t count = i ? _countof(formats) : _countof(separators);
				for (size_t j=0; j<count; ++j) SendMessage(box,CB_ADDSTRING,0,reinterpret_cast<LPARAM>(items[j]));
				int selection = 0;
				if (i) selection = static_cast<int>(input.options.format[i-1]);
				else for (int j=0; j<static_cast<int>(_countof(candidates)); ++j)
					if (candidates[j]==input.options.delimiter) selection = j+1;
				SendMessage(box,CB_SETCURSEL,selection,0);
			}
			for (int i=0;i<3;++i) {
				add(L"STATIC",L"",SS_LEFT,93+i,14+214*i,70,204,22);
				auto box=add(L"COMBOBOX",L"",CBS_DROPDOWNLIST|WS_TABSTOP|WS_VSCROLL,103+i,14+214*i,94,204,250);
				auto item=[&](LPCWSTR name){SendMessageW(box,CB_ADDSTRING,0,reinterpret_cast<LPARAM>(name));};
				item(lang::csvAuto());
				int selection=0;
				if (i==0) {
					for (int j=1;j<static_cast<int>(_countof(csvPages));++j) {
						item(pageNames[j]);
						if (input.options.page==csvPages[j]) selection=j;
					}
					const auto& bytes=input.bytes;
					if (bytes.starts_with("\xEF\xBB\xBF") || bytes.starts_with("\xFF\xFE") || bytes.starts_with("\xFE\xFF"))
						EnableWindow(box,FALSE);
				} else if (i==1) {
					for (int j=0;j<static_cast<int>(_countof(fx::codes));++j) {
						item((std::wstring(fx::currencyNames[j]())+L" ("+fx::codes[j]+L")").c_str());
						if (input.options.currency==fx::codes[j]) selection=j+1;
					}
				} else {
					item(lang::csvKeep()); item(lang::csvOmit());
					selection=input.options.duplicates;
				}
				SendMessage(box,CB_SETCURSEL,selection,0);
			}
			auto odo=add(L"BUTTON",lang::csvOdo(),BS_AUTOCHECKBOX|WS_TABSTOP,106,14,126,204,25);
			SendMessage(odo,BM_SETCHECK,input.options.odometer ? BST_CHECKED : BST_UNCHECKED,0);
			add(L"STATIC",lang::dayOrder(),SS_LEFT,109,228,130,180,23);
			auto dates=add(L"COMBOBOX",L"",CBS_DROPDOWNLIST|WS_TABSTOP,107,442,126,204,150);
			for(auto name:{lang::csvAuto(),L"DD/MM/YYYY",L"MM/DD/YYYY"}) SendMessageW(dates,CB_ADDSTRING,0,reinterpret_cast<LPARAM>(name));
			SendMessage(dates,CB_SETCURSEL,input.options.dateOrder,0);
			add(L"STATIC",lang::limitKm(),SS_LEFT,130,14,158,180,22);
			add(L"EDIT",input.options.limit.c_str(),ES_AUTOHSCROLL|WS_TABSTOP,120,14,181,162,26);
			add(L"STATIC",lang::period(),SS_LEFT,131,186,158,243,22);
			auto period=add(L"EDIT",input.options.period.c_str(),ES_AUTOHSCROLL|WS_TABSTOP,121,186,181,245,26);
			SendMessageW(period,EM_SETCUEBANNER,TRUE,reinterpret_cast<LPARAM>(L"2025 / 2025-Q1 / 2025-01"));
			add(L"STATIC",lang::csvOdo(),SS_LEFT,132,442,158,204,22);
			auto gap=add(L"COMBOBOX",L"",CBS_DROPDOWNLIST|WS_TABSTOP,123,442,181,204,120);
			for(auto name:{lang::bridge(),lang::restart()}) SendMessageW(gap,CB_ADDSTRING,0,reinterpret_cast<LPARAM>(name));
			SendMessage(gap,CB_SETCURSEL,input.options.restart,0);
			add(L"STATIC",lang::alias(),SS_LEFT,133,14,214,180,22);
			auto aliases=add(L"EDIT",input.options.aliases.c_str(),ES_AUTOHSCROLL|WS_TABSTOP,122,14,237,417,26);
			SendMessageW(aliases,EM_SETCUEBANNER,TRUE,reinterpret_cast<LPARAM>(L"A=Car1; B=Car1"));
			add(L"BUTTON",lang::applyView(),WS_TABSTOP,124,442,235,204,29);
			add(L"STATIC",lang::pickCars(),SS_LEFT,139,660,12,200,23);
			auto list=add(WC_LISTVIEWW,L"",WS_BORDER|WS_TABSTOP|LVS_REPORT|LVS_NOCOLUMNHEADER|LVS_SINGLESEL,140,660,36,200,335);
			ListView_SetExtendedListViewStyle(list,LVS_EX_CHECKBOXES|LVS_EX_FULLROWSELECT|LVS_EX_DOUBLEBUFFER);
			LVCOLUMNW col{};col.mask=LVCF_WIDTH;col.cx=MulDiv(198,w,874)-GetSystemMetrics(SM_CXVSCROLL);
			ListView_InsertColumn(list,0,&col);
			add(L"BUTTON",lang::allCars(),WS_TABSTOP,141,660,379,200,27);
			add(L"BUTTON",lang::noCars(),WS_TABSTOP,142,660,410,200,27);
			auto share=add(L"BUTTON",lang::estimateDays(),WS_TABSTOP|BS_AUTOCHECKBOX,143,14,450,350,30);
			SendMessage(share,BM_SETCHECK,input.options.prorate?BST_CHECKED:BST_UNCHECKED,0);
		}
		add(L"EDIT",L"",ES_READONLY|ES_MULTILINE|ES_AUTOHSCROLL|ES_AUTOVSCROLL|WS_TABSTOP|WS_HSCROLL|WS_VSCROLL,
			previewId,14,details?14:270,632,details?313:167);
		if (details) {
			add(L"BUTTON",L"←",WS_TABSTOP,previousId,14,340,44,30);
			add(L"STATIC",L"",SS_CENTER|SS_CENTERIMAGE,113,62,340,115,30);
			add(L"BUTTON",L"→",WS_TABSTOP,nextId,181,340,44,30);
		} else add(L"BUTTON",lang::csvCancel(),WS_TABSTOP,IDCANCEL,399,340,118,30);
		add(L"BUTTON",details ? lang::csvClose() : lang::importCsv(),WS_TABSTOP|BS_DEFPUSHBUTTON,IDOK,525,340,121,30);
		Refresh(dlg);
	}

	static INT_PTR CALLBACK Proc(HWND dlg, UINT message, WPARAM w, LPARAM l) {
		try {
			auto state = reinterpret_cast<CsvReview*>(GetWindowLongPtrW(dlg,DWLP_USER));
			if (message == WM_INITDIALOG) {
				SetWindowLongPtrW(dlg,DWLP_USER,l);
				reinterpret_cast<CsvReview*>(l)->Init(dlg);
				return TRUE;
			}
			if (!state) return FALSE;
			if(message==WM_NOTIFY && !state->filling && !state->details) {
				auto change=reinterpret_cast<NMLISTVIEW*>(l);
				if(change->hdr.idFrom==140 && change->hdr.code==LVN_ITEMCHANGED &&
					((change->uOldState^change->uNewState)&LVIS_STATEIMAGEMASK)) {
					state->selectionChanged=true;
					EnableWindow(GetDlgItem(dlg,IDOK),FALSE);
				}
			}
			if(message!=WM_COMMAND) return FALSE;
			const auto id = LOWORD(w);
			if(id==141 || id==142) {
				ListView_SetCheckState(GetDlgItem(dlg,140),-1,id==141);
				return TRUE;
			}
			if(id>=120 && id<=122 && HIWORD(w)==EN_CHANGE) {
				EnableWindow(GetDlgItem(dlg,IDOK),FALSE);
				return TRUE;
			}
			if (id == IDCANCEL || id == IDOK) {
				if (id == IDCANCEL || state->details || (state->result.Ready() && IsWindowEnabled(GetDlgItem(dlg,IDOK)))) EndDialog(dlg,id);
				return TRUE;
			}
			if (!state->details && (((id>=100 && id<=105 || id==107 || id==123) && HIWORD(w)==CBN_SELCHANGE) || ((id==106 || id==124 || id==143) && HIWORD(w)==BN_CLICKED))) {
				auto read=[&](int control) {
					auto edit=GetDlgItem(dlg,control);
					std::wstring value(GetWindowTextLengthW(edit)+1,L'\0');
					value.resize(GetWindowTextW(edit,value.data(),static_cast<int>(value.size())));
					return value;
				};
				state->input.options.limit=read(120);
				state->input.options.period=read(121);
				auto aliases=read(122);
				std::set<std::wstring> checked;
				if(aliases!=state->input.options.aliases) {
					state->input.options.selected.clear();
				} else if(state->selectionChanged) {
					for(size_t i=0;i<state->vehicles.size();++i)
						if(ListView_GetCheckState(GetDlgItem(dlg,140),static_cast<int>(i))) checked.insert(state->vehicles[i]);
					if(checked.empty() && !state->vehicles.empty()) {
						SetDlgItemTextW(dlg,previewId,lang::noMatches());
						EnableWindow(GetDlgItem(dlg,IDOK),FALSE);return TRUE;
					}
					if(checked.size()==state->vehicles.size()) checked.clear();
					state->input.options.selected=std::move(checked);
				}
				state->input.options.aliases=std::move(aliases);
				const auto selected = id==124 ? 0 : SendDlgItemMessageW(dlg,id,id==106||id==143?BM_GETCHECK:CB_GETCURSEL,0,0);
				if (selected == CB_ERR) return TRUE;
				if (id == 100) state->input.options.delimiter = selected ? candidates[selected-1] : 0;
				else if (id==103) state->input.options.page=csvPages[selected];
				else if (id==104) state->input.options.currency=selected ? fx::codes[selected-1] : nullptr;
				else if (id==105) state->input.options.duplicates=static_cast<int>(selected);
				else if (id==107) state->input.options.dateOrder=static_cast<int>(selected);
				else if (id==106) state->input.options.odometer=selected==BST_CHECKED;
				else if (id==123) state->input.options.restart=selected!=0;
				else if (id==143) state->input.options.prorate=selected==BST_CHECKED;
				else if (id!=124) state->input.options.format[id-101] = static_cast<CsvFormat>(selected);
				if (!CsvJob{state->input}.Run(dlg,state->result)) { EndDialog(dlg,IDCANCEL); return TRUE; }
				state->Refresh(dlg);
				return TRUE;
			}
			if (state->details && (id==previousId || id==nextId)) {
				if (id==previousId && state->page) --state->page;
				if (id==nextId && (state->page+1)*pageSize<state->Count()) ++state->page;
				state->Refresh(dlg);
				return TRUE;
			}
			return FALSE;
		} catch (const std::bad_alloc&) {
			EndDialog(dlg,-1);
			return TRUE;
		}
	}

	struct alignas(DWORD) Layout {
		DLGTEMPLATE dialog{};
		WORD menu{}, cls{}, title{}, points = 9;
		WCHAR font[16] = L"Segoe UI";
		Layout() {
			dialog.style = WS_POPUP|WS_CAPTION|WS_SYSMENU|DS_MODALFRAME|DS_CENTER|DS_SETFONT;
			dialog.cx = 400;
			dialog.cy = 258;
		}
	};

	bool Show(HWND owner) {
		Layout layout;
		if(!details) {layout.dialog.cy=317;layout.dialog.cx=524;}
		const auto before = input.options;
		const auto button = DialogBoxIndirectParamW(GetModuleHandle(nullptr),&layout.dialog,owner,Proc,reinterpret_cast<LPARAM>(this));
		if (button != IDOK) input.options = before;
		if (button == -1) MessageBox(owner,lang::memory(),lang::error(),MB_ICONERROR);
		return button == IDOK;
	}
};

static CsvInput currentCsv{};
static CsvResult currentReport{};
bool HasCsvIssues() { return !currentReport.issues.empty() || !currentReport.warnings.empty(); }

void ShowHistoryCache(HWND owner) {
	size_t bytes;
	auto dates=fx::CachedDays(bytes);
	CsvReview view{currentCsv,currentReport,true};
	view.reportTitle=lang::cacheList();
	view.report.push_back(std::wstring(lang::cacheList())+L"   "+std::to_wstring(dates.size())+
		L"   ·   "+lang::FormatNumbers(std::to_wstring(bytes))+L" B"+(fx::HistoryBusy()?L"   …":L""));
	for(size_t i=0;i<dates.size();i+=5) {
		std::wstring group;
		for(size_t j=i;j<dates.size() && j<i+5;++j) group+=dates[j]+L"    ";
		view.report.push_back(group);
	}
	view.Show(owner);
}

static void CommitImport(HWND owner, CsvResult&& result, void (*callback)(HWND,LPCWSTR,bool), bool newUnits=true) {
	g_records = std::move(result.records);
	currentReport = std::move(result);
	ListView_DeleteAllItems(g_hListData);
	callback(owner,newUnits ? currentReport.header.currency : nullptr,currentReport.header.miles);
	if (HasCsvIssues()) CsvReview{currentCsv,currentReport,true}.Show(owner);
}

void ReviewCSV(HWND owner, bool errorsOnly, void (*onReparsed)(HWND,LPCWSTR,bool)) {
	if (currentCsv.text.empty()) return;
	try {
		if (errorsOnly) {
			if (HasCsvIssues()) CsvReview{currentCsv,currentReport,true}.Show(owner);
			return;
		}
		auto draft=currentCsv;
		CsvResult result;
		if (!CsvJob{draft}.Run(owner,result)) return;
		if (CsvReview{draft,result,false}.Show(owner) && result.Ready()) {
			if(!SavePreferences(draft.options)) MessageBoxW(owner,lang::savePrefs(),lang::warning(),MB_ICONWARNING);
			const bool newUnits=draft.options.currency!=currentCsv.options.currency ||
				draft.options.page!=currentCsv.options.page || draft.options.delimiter!=currentCsv.options.delimiter;
			currentCsv=std::move(draft);
			CommitImport(owner,std::move(result),onReparsed,newUnits);
		}
	} catch (const std::bad_alloc&) {
		MessageBox(owner,lang::memory(),lang::error(),MB_ICONERROR);
	}
}
