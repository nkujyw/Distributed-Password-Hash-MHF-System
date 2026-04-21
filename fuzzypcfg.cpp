#include<iostream>
#include<fstream>
#include<queue>
#include<time.h>
#include<algorithm>
#include<iomanip>
#include<math.h>
#include<cstring>
#include<string>
#include <cstdio>
using namespace std;

#include "Trie.h"

#define MAX_LINE_LENGTH 50

char trainword[MAX_WORD_LENGTH];
char scoreword[MAX_WORD_LENGTH];

// The count for each of the three rules: Concatenation, Leet, and Misspelling.
double con = 0; 
double leet = 0;
double mis = 0;
double ins = 0;
double sd = 0;
double qd = 0;

double scorecon = 0;
double scoreleet = 0;
double scoreins = 0;
double scoresd = 0;
double scoreqd = 0;

double wordcnt = 0;
double digitcnt = 0;
double chcnt = 0;
double spcnt = 0;

// The temporary variables corresponding to each rule.
double tmpcon = 0;
double tmpleet = 0;
double tmpmis = 0;
double tmpins = 0;
double tmpsd = 0;
double tmpqd = 0;

// The probabilities of the three rules after training.
double pcon = 0;
double pleet = 0;
double pmis = 0;
double pins = 0;
double psd = 0;
double pqd = 0;

// The total count for each of the four components.
double L = 0;
double D = 0;
double S = 0;
double C = 0;

// The minimum count for each of the four components.
double minL = 0;
double minD = 0;
double minS = 0;
double minC = 0;

Trie<char> *DictTree = new Trie<char>();	// The Trie tree storing the content of the dictionary.
Trie<char> *LetterTree = new Trie<char>();	// The Trie tree storing the words.
Trie<char> *DigitTree = new Trie<char>();	// The Trie tree storing numbers.
Trie<char> *SpecialTree = new Trie<char>();	// The Trie tree storing special characters.
Trie<char> *CharacterTree = new Trie<char>();	// The Trie tree storing non-word letters.

// A temporary storage for items to be inserted into the tree.
struct tmptable {
	char str[MAX_WORD_LENGTH][MAX_WORD_LENGTH];
	int length;
};

tmptable LetterTable;
tmptable DigitTable;
tmptable SpecialTable;
tmptable CharacterTable;

// The rule corresponding to Leet (substitution of letters with similar-looking numbers or symbols).
char leetsrc[6] = {'@', '3', '0', '$', '1', '7'}; // The rule corresponding to numbers or special characters, etc.
char leetdes[6] = {'a', 'e', 'o', 's', 'i', 't'}; // The rule corresponding to letters.

void clear() {
	LetterTable.length = 0;
	DigitTable.length = 0;
	SpecialTable.length = 0;
	CharacterTable.length = 0;
	tmpcon = 0;tmpleet = 0; //tmpmis = 0;tmpins = 0;
}

bool isDigit(char ch) {
	return ch >= '0' && ch <= '9';
}

bool isAlpha(char ch) {
	return (ch >= 'A' && ch <= 'Z') || (ch >= 'a' && ch <= 'z');
}

// Convert uppercase letters to lowercase.
void lowercase(char *word) {
	int len = strlen(word);
	for (int i = 0;i < len;i++) {
		if (word[i] >= 'A' && word[i] <= 'Z')
			word[i] = word[i] - 'A' + 'a';
	}
}

// Constructing a Trie tree for the dictionary.
void CreateDictTree(char *FILE_DICT) {
	ifstream filedict;
	filedict.open(FILE_DICT);
	if (!filedict)
		cout << "filedict error" << endl;

	int ln = 0;
	char password[1000];
	int count = 0;
	while (!filedict.eof()) {
		ln++;
		//	break;
		//if (ln == 10975060)
		//	cout << ln << endl;
		//	continue;
		//if (ln > 19705060 && ln%100000 ==0)
		//	cout << ln << endl;
		filedict >> count;
		filedict.getline(password,1000);
		int l = strlen(password);

		// Ignore passwords with a length less than 3.
		if (l <= 3|| l > 30) {
			//cout << ln << " <3 " << password << endl;
			continue;
		}

		for (int i = 0;i < l;i++)
			password[i] = password[i+1];
		
		password[l] = '\0';
		l--;

		strcpy(trainword,password);

		l = strlen(trainword);
		lowercase(trainword);
		//strcpy(dict[dictidx],trainword);
		//dictidx++;
		// Insert the word into the Trie tree.
		DictTree->insert(trainword,l,count);	
	}
	filedict.close();
}

bool allmatch(char *word) {
	char result[MAX_WORD_LENGTH];

	int len = strlen(word);
	int start = 0;
	int end = 0;
	while(1) {
		result[0] = '\0';
		end = DictTree->match(word,result,len,start);
		if (end == start) {
			LetterTable.length = 0;	// Match failed, clearing the LetterTable.
			tmpcon = 0;
			return false;
		} else {
			int idx = LetterTable.length; // Possibly insert into the word tree, put it into the temporary table.
			strcpy(LetterTable.str[idx],result);
			LetterTable.length++;
		}
		start = end;
		if (start == len)
			break;
		tmpcon++; // con+1
	}
	return true;
}

bool useleet(char *pw) {
	int len = strlen(pw);
	int flag = 0;
	for (int i = 0;i < len;i++) {
		for (int j = 0;j < 6;j++) {
			if (pw[i] == leetsrc[j]) {
				flag = 1;
				break;
			}
		}
		if (flag == 1)
			break;
	}
	if (flag == 0)
		return false;
	
	// If the character leet does not appear in pw, return false directly

	char tmppw[MAX_WORD_LENGTH];
	strcpy(tmppw,pw);

	for (int i = 0;i <= len;i++) {
		for (int j = 0;j < 6;j++) {
			if (leetsrc[j] == tmppw[i]) {
				tmppw[i] = leetdes[j];
				tmpleet++;
				break;
			}
		}
	}
	return allmatch(tmppw);
}

bool usesd(char *pw) {
	char c = pw[0];
	if (c >= 'A' && c <= 'Z')
		return true;
	return false;
}

bool useqd(char *pw) {
	int flag = 0;
	int len = strlen(pw);
	for (int i = 0;i < len;i++) {
		char c = pw[i];
		if (!isAlpha(c))
			continue;
		else
			flag = 1;
		if (c <'A' || c > 'Z')
			return false;
	}
	if (flag)
		return true;
	return false;
}

bool useins(char *pw) {
	int len = strlen(pw);
	int j = 0;
	char tmppw[MAX_WORD_LENGTH];
	int flag1 = 0;
	int flag2 = 0;
	int flag3 = 0;
	for (int i = 0;i < len;i++) {
		char c = pw[i];
		if (isAlpha(c)) {
			tmppw[j++] = c;
			flag1 = 1;
			if (flag2)
				flag3 = 1;
		} else {
			if (flag1)
				flag2 = 1;
		}
	}
	tmppw[j] = '\0';
	if (flag3)
		return allmatch(tmppw);
	return false;
}

// Enter the password pw, analyze the rules and components used for this password
void parse(char *pw) {
	bool flag;
	flag = allmatch(pw);
	if (flag == true)
		return;
	else
		clear();
	/*//insert
	flag = useins(pw);
	if (flag == true) {
		tmpins++;
		return;
	}
	else
		clear();*/
	//leet
	flag = useleet(pw);
	if (flag == true)
		return;
	else
		clear();
/*	//misspelling
	flag = usemis(pw);
	if (flag == true)
		return;
	else
		clear();*/

	char result[MAX_WORD_LENGTH];

	int len = strlen(pw);
	int start_ = 0;
	int end_ = 0;
	char tmpword[MAX_WORD_LENGTH];
	while(1) {
		result[0] = '\0';
		end_ = DictTree->match(pw,result,len,start_);
		if (end_ == start_) {
			for (int i = start_;i < len;i++)
				tmpword[i-start_] = pw[i];
			tmpword[len-start_] = '\0';
			break;
		} else {
			// May be inserted into the word tree and placed in a temporary table
			int idx = LetterTable.length;			
			strcpy(LetterTable.str[idx],result);
			LetterTable.length++;
		}
		start_ = end_;
		if (start_ == len)
			break;
		tmpcon++; // con+1
	}

	// None of the above are satisfied, split, call parseretter()
	// 0:letter	1:digit	2:special
	int start[3] = {0,0,0};
	int end[3] = {0,0,0};
	int cur;
	int nextcur;

	len = strlen(tmpword);
	if (isAlpha(tmpword[0])) {
		cur = 0;
		end[0] = 1;
	} else if (isDigit(tmpword[0])) {
		cur = 1;
		end[1] = 1;
	} else {
		cur = 2;
		end[2] = 1;
	}

	for (int i = 1;i < len;i++) {
		if (isAlpha(tmpword[i])) {
			if (cur == 0)
				continue;
			else {
				end[cur] = i;
				nextcur = 0;
				start[0] = i;
			}
		} else if (isDigit(tmpword[i])) {
			if (cur == 1)
				continue;
			else {
				end[cur] = i;
				nextcur = 1;
				start[1] = i;
			}
		} else {
			if (cur == 2)
				continue;
			else {
				end[cur] = i;
				nextcur = 2;
				start[2] = i;
			}
		}
		tmpcon++;
		int j;

		if (cur == 0) {
			int idx = CharacterTable.length;
			for (j = 0;j < end[cur]-start[cur];j++) {
				CharacterTable.str[idx][j] = tmpword[j+start[cur]];
			}
			CharacterTable.str[idx][j] = '\0';
			CharacterTable.length++;
		}

		if (cur == 1) {
			int idx = DigitTable.length;
			for (j = 0;j < end[cur]-start[cur];j++) {
				DigitTable.str[idx][j] = tmpword[j+start[cur]];
			}
			DigitTable.str[idx][j] = '\0';
			DigitTable.length++;
		}

		if (cur == 2) {
			int idx = SpecialTable.length;
			for (j = 0;j < end[cur]-start[cur];j++) {
				SpecialTable.str[idx][j] = tmpword[j+start[cur]];
			}
			SpecialTable.str[idx][j] = '\0';
			SpecialTable.length++;
		}
		cur = nextcur;
	}

	end[cur] = len;
	int j;

	if (cur == 0) {
		int idx = CharacterTable.length;
		for (j = 0;j < end[cur]-start[cur];j++) {
			CharacterTable.str[idx][j] = tmpword[j+start[cur]];
		}
		if (j != MAX_WORD_LENGTH)
			CharacterTable.str[idx][j] = '\0';
		CharacterTable.length++;
	}

	if (cur == 1) {
		int idx = DigitTable.length;
		for (j = 0;j < end[cur]-start[cur];j++) {
			DigitTable.str[idx][j] = tmpword[j+start[cur]];
		}
		if (j != MAX_WORD_LENGTH)
			DigitTable.str[idx][j] = '\0';
		DigitTable.length++;
	}

	if (cur == 2) {
		int idx = SpecialTable.length;
		for (j = 0;j < end[cur]-start[cur];j++) {
			SpecialTable.str[idx][j] = tmpword[j+start[cur]];
		}
		if (j != MAX_WORD_LENGTH)
			SpecialTable.str[idx][j] = '\0';
		SpecialTable.length++;
	}

}

//新加的，保存节点
void saveTrie(TrieNode<char>* node, string current_prefix, ofstream& outfile) {
    if (node == nullptr) return;

    // 如果当前节点是一个有效组件的结尾（count > 0），就把它和频率写入文件
    if (node->count > 0) {
        outfile << current_prefix << "\t" << node->count << endl;
    }

    // 递归地遍历所有子节点
    TrieNode<char>* child = node->firstSon;
    while (child != nullptr) {
        // C++中，char* 不能直接与 string 相加，需要先转换为string
        string child_char_str(1, *(child->info));
        saveTrie(child, current_prefix + child_char_str, outfile);
        child = child->rightBrother;
    }
}

//计算评分
// **** 请将这个函数添加到 main 函数的外部 ****
double calculate_score() {
    double score = 1.0;

    // 乘以规则的概率
    for (int i = 0; i < tmpcon; i++) score *= pcon;
    for (int i = 0; i < tmpleet; i++) score *= pleet;
    for (int i = 0; i < tmpsd; i++) score *= psd;
    for (int i = 0; i < tmpqd; i++) score *= pqd;

    // 乘以各个组件的概率
    for (int i = 0; i < LetterTable.length; i++) {
        int p = LetterTree->find(LetterTable.str[i], strlen(LetterTable.str[i]));
        if (p == 0) p = minL; // 如果未找到，使用最小频率
        score *= p / L;
    }

    for (int i = 0; i < DigitTable.length; i++) {
        int p = DigitTree->find(DigitTable.str[i], strlen(DigitTable.str[i]));
        if (p == 0) p = minD;
        score *= p / D;
    }

    for (int i = 0; i < SpecialTable.length; i++) {
        int p = SpecialTree->find(SpecialTable.str[i], strlen(SpecialTable.str[i]));
        if (p == 0) p = minS;
        score *= p / S;
    }

    for (int i = 0; i < CharacterTable.length; i++) {
        int p = CharacterTree->find(CharacterTable.str[i], strlen(CharacterTable.str[i]));
        if (p == 0) p = minC;
        score *= p / C;
    }

    return score;
}

// 新加的，保存解析结果到文件
void log_components_for_batch() {
    // 使用 ios::app 模式进行并发安全的追加写入
    ofstream log_file("new_components.log", ios::app); 

    // --- 记录规则 (格式: RULE \t 规则名 \t 次数) ---
    if (tmpcon > 0)  log_file << "RULE\tcon\t" << tmpcon << endl;
    if (tmpleet > 0) log_file << "RULE\tleet\t" << tmpleet << endl;
    if (tmpsd > 0)   log_file << "RULE\tsd\t" << tmpsd << endl;
    if (tmpqd > 0)   log_file << "RULE\tqd\t" << tmpqd << endl;

    // --- 记录组件 (格式: COMP \t 类型 \t 组件字符串) ---
    for (int i = 0; i < LetterTable.length; i++) {
        log_file << "COMP\tLetter\t" << LetterTable.str[i] << endl;
    }
    for (int i = 0; i < DigitTable.length; i++) {
        log_file << "COMP\tDigit\t" << DigitTable.str[i] << endl;
    }
    for (int i = 0; i < SpecialTable.length; i++) {
        log_file << "COMP\tSpecial\t" << SpecialTable.str[i] << endl;
    }
    for (int i = 0; i < CharacterTable.length; i++) {
        log_file << "COMP\tCharacter\t" << CharacterTable.str[i] << endl;
    }

    log_file.close();
}int main(int argc, char *argv[]) {
    // 检查命令行参数
    if (argc < 2) {
        cerr << "Usage: " << endl;
        cerr << "  " << argv[0] << " train <FILE_DICT> <FILE_TRAINING>" << endl;
        cerr << "  " << argv[0] << " score <FILE_DICT>" << endl;
		cerr << "  " << argv[0] << " rescore <FILE_DICT> <INPUT_PSM_FILE> <OUTPUT_PSM_FILE> [<MODEL_DIR>]" << endl;
        return 1;
    }

    string mode = argv[1];

    if (mode == "train") {
        // --- 训练模式 ---
        if (argc != 4) {
            cerr << "Usage for train mode: " << argv[0] << " train <FILE_DICT> <FILE_TRAINING>" << endl;
            return 1;
        }
        cout << "--- Running in TRAIN mode ---" << endl;
        char *FILE_DICT = argv[2];
        char *FILE_TRAINING = argv[3];

        // =================================================================
        // 步骤 1: 恢复原始的训练逻辑
        // =================================================================
        cout << "Step 1: Creating dictionary tree..." << endl;
        CreateDictTree(FILE_DICT);

        cout << "Step 2: Parsing training file and learning patterns..." << endl;
        ifstream filetraining(FILE_TRAINING);
        if (!filetraining) {
            cerr << "Error: Cannot open training file " << FILE_TRAINING << endl;
            return 1;
        }

        int count = 0;
        char password[50];
        int totalcount = 0;
        int ln = 0;
        while (filetraining >> count) {
            filetraining.getline(password, 50);

            clear();
            tmpsd = 0;
            tmpqd = 0;
            ln++;
            if (ln % 100000 == 0) {
                cout << "  Processed " << ln << " lines..." << endl;
            }

            totalcount += count;
            int l = strlen(password);
            if (l > 30) continue;

            for (int i = 0; i < l; i++) password[i] = password[i+1];
            password[l] = '\0';
            l--;

            strcpy(trainword, password);

            if (usesd(trainword)) tmpsd++;
            if (useqd(trainword)) tmpqd++;
            lowercase(trainword);

            parse(trainword);

            con += tmpcon * count;
            leet += tmpleet * count;
            sd += tmpsd * count;
            qd += tmpqd * count;

            for (int i = 0; i < LetterTable.length; i++) LetterTree->insert(LetterTable.str[i], strlen(LetterTable.str[i]), count);
            L += LetterTable.length * count;

            for (int i = 0; i < DigitTable.length; i++) DigitTree->insert(DigitTable.str[i], strlen(DigitTable.str[i]), count);
            D += DigitTable.length * count;

            for (int i = 0; i < SpecialTable.length; i++) SpecialTree->insert(SpecialTable.str[i], strlen(SpecialTable.str[i]), count);
            S += SpecialTable.length * count;

            for (int i = 0; i < CharacterTable.length; i++) CharacterTree->insert(CharacterTable.str[i], strlen(CharacterTable.str[i]), count);
            C += CharacterTable.length * count;
        }
        filetraining.close();
        cout << "Training parse completed. Total passwords processed: " << totalcount << endl;

        pcon = con / totalcount;
        pleet = leet / totalcount;
        psd = sd / totalcount;
        pqd = qd / totalcount;

        cout << "Step 3: Probabilities calculated." << endl;

        // =================================================================
        // 步骤 2: 增加保存模型的功能
        // =================================================================
        cout << "Step 4: Saving model to files..." << endl;

        // 2.1 保存统计数据
        ofstream stats_file("models_original/model_stats.txt");
        stats_file << "pcon " << pcon << endl;
        stats_file << "pleet " << pleet << endl;
        stats_file << "psd " << psd << endl;
        stats_file << "pqd " << pqd << endl;
        stats_file << "L " << L << endl;
        stats_file << "D " << D << endl;
        stats_file << "S " << S << endl;
        stats_file << "C " << C << endl;
        stats_file.close();
        cout << "  Saved model_stats.txt" << endl;

        // 2.2 保存Trie树
        ofstream letter_file("models_original/model_letter.txt");
        saveTrie(LetterTree->root, "", letter_file);
        letter_file.close();
        cout << "  Saved model_letter.txt" << endl;

        ofstream digit_file("models_original/model_digit.txt");
        saveTrie(DigitTree->root, "", digit_file);
        digit_file.close();
        cout << "  Saved model_digit.txt" << endl;

        ofstream special_file("models_original/model_special.txt");
        saveTrie(SpecialTree->root, "", special_file);
        special_file.close();
        cout << "  Saved model_special.txt" << endl;

        ofstream character_file("models_original/model_character.txt");
        saveTrie(CharacterTree->root, "", character_file);
        character_file.close();
        cout << "  Saved model_character.txt" << endl;

        // 注意：DictTree 通常不需要保存，因为它是在运行时从原始字典文件直接加载的。
        // 但如果需要，也可以用同样的方式保存。

        cout << "--- Training finished successfully! ---" << endl;


    } 
	else if (mode == "score"){
		// --- 评分模式 ---
		if (argc != 3&& argc != 4) {
    		cerr << "Usage for score mode: " << argv[0] << " score <FILE_DICT>" << endl;
   			return 1;
		}
		cout << "--- Running in SCORE mode ---" << endl;
		char* FILE_DICT = argv[2];

		// 步骤 1: 加载模型
		cout << "Step 1: Loading model..." << endl;

		// 1.1 加载基础词典，用于解析密码
		CreateDictTree(FILE_DICT);

		// 1.2 加载统计数据
		ifstream stats_file("models_original/model_stats.txt");
		if (!stats_file) {
    		cerr << "Error: model_stats.txt not found. Please run train mode first." << endl;
    		return 1;
		}
		string key;
		while (stats_file >> key) {
    		if (key == "pcon") stats_file >> pcon;
    		else if (key == "pleet") stats_file >> pleet;
    		else if (key == "psd") stats_file >> psd;
    		else if (key == "pqd") stats_file >> pqd;
    		else if (key == "L") stats_file >> L;
   			else if (key == "D") stats_file >> D;
    		else if (key == "S") stats_file >> S;
    		else if (key == "C") stats_file >> C;
		}
		stats_file.close();
		cout << "  Loaded model_stats.txt" << endl;

		// 1.3 加载Trie树
		// 为了简化，这里假设所有模型文件都存在。可以添加文件存在性检查。
		string component;
		int frequency;

		ifstream letter_file("models_original/model_letter.txt");
		while (letter_file >> component >> frequency) {
    		LetterTree->insert(component.c_str(), component.length(), frequency);
		}
		letter_file.close();
		cout << "  Loaded model_letter.txt" << endl;

		ifstream digit_file("models_original/model_digit.txt");
		while (digit_file >> component >> frequency) {
    		DigitTree->insert(component.c_str(), component.length(), frequency);
		}
		digit_file.close();
		cout << "  Loaded model_digit.txt" << endl;

		ifstream special_file("models_original/model_special.txt");
		while (special_file >> component >> frequency) {
    		SpecialTree->insert(component.c_str(), component.length(), frequency);
		}
		special_file.close();
		cout << "  Loaded model_special.txt" << endl;

		ifstream character_file("models_original/model_character.txt");
		while (character_file >> component >> frequency) {
    		CharacterTree->insert(component.c_str(), component.length(), frequency);
		}
		character_file.close();
		cout << "  Loaded model_character.txt" << endl;
		minL = 1.0;
		minD = 1.0;
		minS = 1.0;
		minC = 1.0;
		// 步骤 2: 进入实时评分循环
		cout << "\nModel loaded successfully. Ready to score passwords." << endl;
		cout << "Enter a password and press Enter (or Ctrl+C to exit):" << endl;

		string command, password_to_score;
		while (cin >> command >> password_to_score) {
    		clear();
    		tmpsd = 0;
    		tmpqd = 0;

    		char scoreword[MAX_WORD_LENGTH];
    		strncpy(scoreword, password_to_score.c_str(), MAX_WORD_LENGTH - 1);
    		scoreword[MAX_WORD_LENGTH - 1] = '\0'; // 确保字符串以null结尾

    		if (usesd(scoreword)) tmpsd++;
    		if (useqd(scoreword)) tmpqd++;
    		lowercase(scoreword);

    		parse(scoreword);
    
    		double final_score = calculate_score();
			
			if (command == "SCORE_AND_LOG") {
    			log_components_for_batch();
			}
    		printf("  -> Probability: %.6e\n", final_score);
			fflush(stdout);
    		cout << "\nEnter another password:" << endl;
		}

	}else if (mode == "rescore") {
        // --- 批量重新评分模式 (C++ 内部循环，非常快) ---
        if (argc != 6) {
            cerr << "Usage for rescore mode: " << argv[0] << " rescore <FILE_DICT> <INPUT_PSM_FILE> <OUTPUT_PSM_FILE> [<MODEL_DIR>]" << endl;
            return 1;
        }
        cout << "--- Running in RESCORE mode ---" << endl;
        char* FILE_DICT = argv[2];
        char* INPUT_PSM = argv[3];
        char* OUTPUT_PSM = argv[4];


		string model_dir = "models_original/"; // 默认模型目录
    	if (argc == 6) { // 如果提供了第 6 个参数
        	model_dir = argv[5]; // 使用提供的目录
        	if (model_dir.back() != '/' && model_dir.back() != '\\') {
            	model_dir += "/"; // 确保路径以斜杠结尾
        	}
    	}

		string file_prefix = "model_";
    	if (model_dir.find("models_dp") != string::npos) file_prefix = "dp_model_"; 
		string stats_path     = model_dir + file_prefix + "stats.txt";
    	string letter_path    = model_dir + file_prefix + "letter.txt";
    	string digit_path     = model_dir + file_prefix + "digit.txt";
    	string special_path   = model_dir + file_prefix + "special.txt";
    	string character_path = model_dir + file_prefix + "character.txt";

		
        // 步骤 1: 加载模型 (和 'score' 模式完全一样)
        cout << "Step 1: Loading model..." << endl;

        // 1.1 加载基础词典
        CreateDictTree(FILE_DICT);

        // 1.2 加载统计数据
        ifstream stats_file(stats_path);
        if (!stats_file) {
            cerr << "Error: model_stats.txt not found." << endl;
            return 1;
        }
        string key;
        while (stats_file >> key) {
            if (key == "pcon") stats_file >> pcon;
            else if (key == "pleet") stats_file >> pleet;
            else if (key == "psd") stats_file >> psd;
            else if (key == "pqd") stats_file >> pqd;
            else if (key == "L") stats_file >> L;
            else if (key == "D") stats_file >> D;
            else if (key == "S") stats_file >> S;
            else if (key == "C") stats_file >> C;
        }
        stats_file.close();
        cout << "  Loaded model_stats.txt" << endl;

        // 1.3 加载Trie树 (和 'score' 模式完全一样)
        string component;
        int frequency;
        ifstream letter_file(letter_path);
        while (letter_file >> component >> frequency) {
            LetterTree->insert(component.c_str(), component.length(), frequency);
        }
        letter_file.close();

        ifstream digit_file(digit_path);
        while (digit_file >> component >> frequency) {
            DigitTree->insert(component.c_str(), component.length(), frequency);
        }
        digit_file.close();

        ifstream special_file(special_path);
        while (special_file >> component >> frequency) {
            SpecialTree->insert(component.c_str(), component.length(), frequency);
        }
        special_file.close();

        ifstream character_file(character_path);
        while (character_file >> component >> frequency) {
            CharacterTree->insert(component.c_str(), component.length(), frequency);
        }
        character_file.close();
        cout << "  Loaded all component Tries." << endl;
        
        // 设置最小频率
        minL = 1.0;
        minD = 1.0;
        minS = 1.0;
        minC = 1.0;

        // 步骤 2: 打开输入和输出文件
        ifstream in_file(INPUT_PSM);
        if (!in_file) {
            cerr << "Error: Cannot open input file " << INPUT_PSM << endl;
            return 1;
        }
        ofstream out_file(OUTPUT_PSM);
        if (!out_file) {
            cerr << "Error: Cannot open output file " << OUTPUT_PSM << endl;
            return 1;
        }

        cout << "Step 2: Starting batch re-scoring..." << endl;
        
        char line_buffer[1024];
        long line_count = 0;
        
        // 步骤 3: 在 C++ 内部循环
        while (in_file.getline(line_buffer, 1024)) {
            line_count++;
            if (line_count % 100000 == 0) {
                cout << "  ... Processed " << line_count << " lines..." << endl;
            }

            string line_str(line_buffer);
            string password;

            // 解析口令 (与 build_cdf.py 逻辑相同)
            size_t tab_pos = line_str.rfind('\t');
            if (tab_pos != string::npos) {
                password = line_str.substr(0, tab_pos);
            } else {
                password = line_str;
            }

            if (password.empty() || password.length() >= MAX_WORD_LENGTH) {
                continue;
            }

            // --- 复用 'score' 模式的计算逻辑 ---
            clear();
            tmpsd = 0;
            tmpqd = 0;

            char scoreword[MAX_WORD_LENGTH];
            strncpy(scoreword, password.c_str(), MAX_WORD_LENGTH - 1);
            scoreword[MAX_WORD_LENGTH - 1] = '\0'; 

            if (usesd(scoreword)) tmpsd++;
            if (useqd(scoreword)) tmpqd++;
            lowercase(scoreword);

            parse(scoreword); //
    
            double final_score = calculate_score(); //
            // --- 逻辑复用结束 ---

            // 写入输出文件，使用科学计数法
            out_file << password << "\t" << scientific << setprecision(6) << final_score << endl;
        }
        
        in_file.close();
        out_file.close();
        cout << "Step 3: Batch re-scoring complete. Total lines: " << line_count << endl;
    };
    return 0;
}