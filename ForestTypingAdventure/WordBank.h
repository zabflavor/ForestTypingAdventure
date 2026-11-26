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

constexpr WordPair kPrimaryWords[] = {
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

constexpr WordPair kJuniorWords[] = {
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

constexpr WordPair kSeniorWords[] = {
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

constexpr WordPair kCet4Words[] = {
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

constexpr WordPair kCet6Words[] = {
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

constexpr WordPair kPostgraduateWords[] = {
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

constexpr WordPair kIeltsWords[] = {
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

constexpr WordPair kGreWords[] = {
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

template <int Count>//函数模版，可以接受不同长度的词表 参数是count 表示传进来的词表有多少条 自动得到条数
constexpr WordBank makeWordBank(const wchar_t* name, const WordPair (&words)[Count]) {
    //words 是参数名。
    //(&words) 表示 words 是一个引用。括号先把 & 和 words 绑在一起。
    //[Count] 说明这个引用连着的是一个长度为 Count 的数组。
    //const WordPair 说明数组里的每一项都是 WordPair，通过 words 可以读取这些词条
    static_assert((Count >= 2), "A word bank needs at least two words for repeat-free selection.");
    //static_assert 叫静态断言，就是让编译器在编译时检查一个条件。条件成立就继续编译，条件不成立就报错，并显示你写的提示
    //保证一个词库里至少有两个词条
    return {name, words, Count};
}

} // namespace word_bank_detail

constexpr WordBank kWordBanks[] = {
    word_bank_detail::makeWordBank(L"小学", word_bank_detail::kPrimaryWords),
    word_bank_detail::makeWordBank(L"初中", word_bank_detail::kJuniorWords),
    word_bank_detail::makeWordBank(L"高中", word_bank_detail::kSeniorWords),
    word_bank_detail::makeWordBank(L"四级", word_bank_detail::kCet4Words),
    word_bank_detail::makeWordBank(L"六级", word_bank_detail::kCet6Words),
    word_bank_detail::makeWordBank(L"考研", word_bank_detail::kPostgraduateWords),
    word_bank_detail::makeWordBank(L"雅思", word_bank_detail::kIeltsWords),
    word_bank_detail::makeWordBank(L"GRE", word_bank_detail::kGreWords)
};
//算出一共几个内置词库
constexpr int kWordBankCount = static_cast<int>(sizeof(kWordBanks) / sizeof(kWordBanks[0]));
