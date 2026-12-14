#pragma once
//WordPair 表示一条词
struct WordPair {
    const wchar_t* chinese;
    const wchar_t* english;
};
//WordBank 表示一整套词库
struct WordBank {
    const wchar_t* name;//词库名
    const WordPair* words;
    int count;//词库里有多少条词
};

namespace word_bank_detail {//是一个命名空间。它给里面的名字加上归属，让代码更好找，名字更清晰

const WordPair kPrimaryWords[] = {
    {L"苹果", L"apple"},
    {L"香蕉", L"banana"},
    {L"兔子", L"rabbit"},
    {L"森林", L"forest"},
    {L"河流", L"river"},
    {L"石头", L"stone"},
    {L"树叶", L"leaf"},
    {L"小鸟", L"bird"},
    {L"蘑菇", L"mushroom"},
    {L"花朵", L"flower"},
    {L"老虎", L"tiger"},
    {L"松鼠", L"squirrel"}
};

const WordPair kJuniorWords[] = {
    {L"学校", L"school"},
    {L"图书馆", L"library"},
    {L"天气", L"weather"},
    {L"早餐", L"breakfast"},
    {L"旅程", L"journey"},
    {L"山脉", L"mountain"},
    {L"假期", L"holiday"},
    {L"图片", L"picture"},
    {L"友好的", L"friendly"},
    {L"分钟", L"minute"},
    {L"锻炼", L"exercise"},
    {L"邻居", L"neighbor"}
};

const WordPair kSeniorWords[] = {
    {L"证据", L"evidence"},
    {L"文化", L"culture"},
    {L"志愿者", L"volunteer"},
    {L"影响", L"influence"},
    {L"污染", L"pollution"},
    {L"好奇心", L"curiosity"},
    {L"必不可少的", L"essential"},
    {L"技术", L"technology"},
    {L"宣布", L"announce"},
    {L"优势", L"advantage"},
    {L"翻译", L"translate"},
    {L"信心", L"confidence"}
};

const WordPair kCet4Words[] = {
    {L"采用", L"adopt"},
    {L"高效的", L"efficient"},
    {L"估算", L"estimate"},
    {L"特征", L"feature"},
    {L"金融", L"finance"},
    {L"表明", L"indicate"},
    {L"维持", L"maintain"},
    {L"取得", L"obtain"},
    {L"恢复", L"recover"},
    {L"预留", L"reserve"},
    {L"策略", L"strategy"},
    {L"转移", L"transfer"}
};

const WordPair kCet6Words[] = {
    {L"分配", L"allocate"},
    {L"含糊的", L"ambiguous"},
    {L"连贯的", L"coherent"},
    {L"约束", L"constrain"},
    {L"争端", L"dispute"},
    {L"多样性", L"diversity"},
    {L"消除", L"eliminate"},
    {L"证明合理", L"justify"},
    {L"观点", L"viewpoint"},
    {L"加强", L"reinforce"},
    {L"可获取的", L"accessible"},
    {L"削弱", L"undermine"}
};

const WordPair kPostgraduateWords[] = {
    {L"清楚表达", L"articulate"},
    {L"归因于", L"attribute"},
    {L"基准", L"benchmark"},
    {L"共识", L"consensus"},
    {L"坚定的信念", L"conviction"},
    {L"演绎推理", L"deduction"},
    {L"基于实证的", L"empirical"},
    {L"框架", L"framework"},
    {L"激励因素", L"incentive"},
    {L"推断", L"inference"},
    {L"参数", L"parameter"},
    {L"不可否认的", L"undeniable"}
};

const WordPair kIeltsWords[] = {
    {L"适应", L"adaptation"},
    {L"生物多样的", L"biodiverse"},
    {L"拥堵", L"congestion"},
    {L"生态系统", L"ecosystem"},
    {L"排放物", L"emissions"},
    {L"栖息地", L"habitat"},
    {L"读写能力", L"literacy"},
    {L"迁移", L"migration"},
    {L"市政的", L"municipal"},
    {L"营养", L"nutrition"},
    {L"接待", L"reception"},
    {L"可再生的", L"renewable"}
};

const WordPair kGreWords[] = {
    {L"异常的", L"aberrant"},
    {L"简朴的", L"austere"},
    {L"勤勉的", L"assiduous"},
    {L"有说服力的", L"cogent"},
    {L"缺乏自信的", L"diffident"},
    {L"短暂的", L"ephemeral"},
    {L"挑剔的", L"fastidious"},
    {L"喋喋不休的", L"garrulous"},
    {L"难以平息的", L"implacable"},
    {L"言简意赅的", L"laconic"},
    {L"执拗的", L"obdurate"},
    {L"务实的", L"pragmatic"}
};

// 在数组转换为指针前计算条数，保证每套词库至少有两个词。
const int kPrimaryWordCount = static_cast<int>(sizeof(kPrimaryWords) / sizeof(kPrimaryWords[0]));
static_assert((kPrimaryWordCount >= 2), "kPrimaryWords needs at least two words.");

const int kJuniorWordCount = static_cast<int>(sizeof(kJuniorWords) / sizeof(kJuniorWords[0]));
static_assert((kJuniorWordCount >= 2), "kJuniorWords needs at least two words.");

const int kSeniorWordCount = static_cast<int>(sizeof(kSeniorWords) / sizeof(kSeniorWords[0]));
static_assert((kSeniorWordCount >= 2), "kSeniorWords needs at least two words.");

const int kCet4WordCount = static_cast<int>(sizeof(kCet4Words) / sizeof(kCet4Words[0]));
static_assert((kCet4WordCount >= 2), "kCet4Words needs at least two words.");

const int kCet6WordCount = static_cast<int>(sizeof(kCet6Words) / sizeof(kCet6Words[0]));
static_assert((kCet6WordCount >= 2), "kCet6Words needs at least two words.");

const int kPostgraduateWordCount = static_cast<int>(sizeof(kPostgraduateWords) / sizeof(kPostgraduateWords[0]));
static_assert((kPostgraduateWordCount >= 2), "kPostgraduateWords needs at least two words.");

const int kIeltsWordCount = static_cast<int>(sizeof(kIeltsWords) / sizeof(kIeltsWords[0]));
static_assert((kIeltsWordCount >= 2), "kIeltsWords needs at least two words.");

const int kGreWordCount = static_cast<int>(sizeof(kGreWords) / sizeof(kGreWords[0]));
static_assert((kGreWordCount >= 2), "kGreWords needs at least two words.");

inline WordBank makeWordBank(const wchar_t* name, const WordPair* words, int count) {
    WordBank bank;
    bank.name = name;
    bank.words = words;
    bank.count = count;
    return bank;
}

} // namespace word_bank_detail

const WordBank kWordBanks[] = {
    word_bank_detail::makeWordBank(L"小学", word_bank_detail::kPrimaryWords, word_bank_detail::kPrimaryWordCount),
    word_bank_detail::makeWordBank(L"初中", word_bank_detail::kJuniorWords, word_bank_detail::kJuniorWordCount),
    word_bank_detail::makeWordBank(L"高中", word_bank_detail::kSeniorWords, word_bank_detail::kSeniorWordCount),
    word_bank_detail::makeWordBank(L"四级", word_bank_detail::kCet4Words, word_bank_detail::kCet4WordCount),
    word_bank_detail::makeWordBank(L"六级", word_bank_detail::kCet6Words, word_bank_detail::kCet6WordCount),
    word_bank_detail::makeWordBank(L"考研", word_bank_detail::kPostgraduateWords, word_bank_detail::kPostgraduateWordCount),
    word_bank_detail::makeWordBank(L"雅思", word_bank_detail::kIeltsWords, word_bank_detail::kIeltsWordCount),
    word_bank_detail::makeWordBank(L"GRE", word_bank_detail::kGreWords, word_bank_detail::kGreWordCount)
};
//算出一共几个内置词库
const int kWordBankCount = static_cast<int>(sizeof(kWordBanks) / sizeof(kWordBanks[0]));
