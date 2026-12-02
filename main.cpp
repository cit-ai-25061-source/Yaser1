#include "KnowLink.h"


#include <iostream>
#include <sstream>
#include <string>
#include <vector>

namespace {

std::string trim(const std::string& text) {
    const std::string::size_type first = text.find_first_not_of(" \t\r\n");
    if (first == std::string::npos) {
        return std::string();
    }
    const std::string::size_type last = text.find_last_not_of(" \t\r\n");
    return text.substr(first, last - first + 1);
}

bool readField(const std::string& prompt, std::string& value) {
    std::cout << prompt;
    std::string line;
    if (!std::getline(std::cin, line)) {
        return false;
    }
    value = trim(line);
    if (value.empty()) {
        std::cout << "Please enter a non-empty value.\n";
        return false;
    }
    if (value.find('|') != std::string::npos) {
        std::cout << "The '|' character is reserved for the knowledge file format.\n";
        return false;
    }
    return true;
}

bool readMenuChoice(int& choice) {
    std::cout << "\nKnowLink - Symbolic Knowledge Engine\n"
              << "1. Add a fact\n"
              << "2. Run inference\n"
              << "3. Query a fact and explain\n"
              << "4. Display all facts\n"
              << "5. Load facts from knowledge.txt\n"
              << "6. Save asserted facts to knowledge.txt\n"
              << "7. Load built-in demo dataset\n"
              << "8. Exit\n"
              << "Choice: ";
    std::string line;
    if (!std::getline(std::cin, line)) {
        return false;
    }
    std::stringstream parser(line);
    if (!(parser >> choice)) {
        choice = 0;
    }
    return true;
}

void addFact(KnowledgeGraph& graph) {
    std::string subject;
    std::string relation;
    std::string object;
    if (!readField("Subject: ", subject) ||
        !readField("Relation: ", relation) ||
        !readField("Object: ", object)) {
        return;
    }
    if (graph.addFact(Fact(subject, relation, object))) {
        std::cout << "Added asserted fact: " << subject << ' ' << relation
                  << ' ' << object << '\n';
    } else {
        std::cout << "That fact already exists.\n";
    }
}

void queryFact(const KnowledgeGraph& graph) {
    std::string subject;
    std::string relation;
    std::string object;
    if (!readField("Subject: ", subject) ||
        !readField("Relation: ", relation) ||
        !readField("Object: ", object)) {
        return;
    }

    const Fact* fact = graph.findFact(subject, relation, object);
    if (fact == 0) {
        std::cout << "No. This fact is not in the knowledge graph.\n";
        return;
    }

    std::cout << "Yes. Explanation (premises before conclusion):\n";
    Explanation(graph).print(*fact, std::cout);
}

void displayFacts(const KnowledgeGraph& graph) {
    const std::vector<Fact>& facts = graph.facts();
    if (facts.empty()) {
        std::cout << "The knowledge graph is empty.\n";
        return;
    }
    for (std::vector<Fact>::const_iterator fact = facts.begin();
         fact != facts.end(); ++fact) {
        std::cout << "- " << fact->subject() << ' ' << fact->relation() << ' '
                  << fact->object();
        if (fact->isAsserted()) {
            std::cout << " [Asserted]";
        } else {
            std::cout << " [Inferred via " << fact->ruleName() << ']';
        }
        std::cout << '\n';
    }
}

void loadDemo(KnowledgeGraph& graph) {
    const Fact demo[] = {
        Fact("Penguin", "is-a", "Bird"),
        Fact("Bird", "is-a", "Animal"),
        Fact("Bird", "has-property", "Feathers")
    };
    unsigned int added = 0;
    for (unsigned int i = 0; i < sizeof(demo) / sizeof(demo[0]); ++i) {
        if (graph.addFact(demo[i])) {
            ++added;
        }
    }
    std::cout << "Loaded " << added << " new demo fact(s). Run inference to "
              << "derive Penguin is-a Animal and Penguin has-property Feathers.\n";
}

} // namespace

int main() {
    KnowledgeGraph graph;
    InferenceEngine engine;
    bool running = true;

    while (running) {
        int choice = 0;
        if (!readMenuChoice(choice)) {
            break;
        }

        switch (choice) {
        case 1:
            addFact(graph);
            break;
        case 2: {
            const unsigned int added = engine.run(graph);
            std::cout << "Inference complete. Newly inferred facts: " << added << "\n";
            break;
        }
        case 3:
            queryFact(graph);
            break;
        case 4:
            displayFacts(graph);
            break;
        case 5: {
            unsigned int loaded = 0;
            if (graph.loadAsserted("knowledge.txt", loaded)) {
                std::cout << "Loaded " << loaded << " new asserted fact(s) from "
                          << "knowledge.txt.\n";
            } else {
                std::cout << "Could not open knowledge.txt for reading.\n";
            }
            break;
        }
        case 6:
            if (graph.saveAsserted("knowledge.txt")) {
                std::cout << "Saved asserted facts to knowledge.txt.\n";
            } else {
                std::cout << "Could not write knowledge.txt.\n";
            }
            break;
        case 7:
            loadDemo(graph);
            break;
        case 8:
            running = false;
            break;
        default:
            std::cout << "Choose a number from 1 to 8.\n";
            break;
        }
    }

    std::cout << "KnowLink closed.\n";
    return 0;
}
