#include "KnowLink.h"

#include <fstream>
#include <sstream>

KnowledgeItem::KnowledgeItem(const std::string& name) : name_(name) {}
KnowledgeItem::~KnowledgeItem() {}

const std::string& KnowledgeItem::name() const {
    return name_;
}

Concept::Concept(const std::string& name) : KnowledgeItem(name) {}

const char* Concept::kind() const {
    return "Concept";
}

Individual::Individual(const std::string& name) : KnowledgeItem(name) {}

const char* Individual::kind() const {
    return "Individual";
}

Fact::Fact(const std::string& subject, const std::string& relation,
           const std::string& object)
    : subject_(subject), relation_(relation), object_(object), id_(0),
      asserted_(true), ruleName_(), parentIds_() {}

Fact::Fact(const std::string& subject, const std::string& relation,
           const std::string& object, bool asserted,
           const std::string& ruleName, const std::vector<FactId>& parentIds)
    : subject_(subject), relation_(relation), object_(object), id_(0),
      asserted_(asserted), ruleName_(ruleName), parentIds_(parentIds) {}

const std::string& Fact::subject() const { return subject_; }
const std::string& Fact::relation() const { return relation_; }
const std::string& Fact::object() const { return object_; }
FactId Fact::id() const { return id_; }
bool Fact::isAsserted() const { return asserted_; }
const std::string& Fact::ruleName() const { return ruleName_; }
const std::vector<FactId>& Fact::parentIds() const { return parentIds_; }

void Fact::setId(FactId id) {
    id_ = id;
}

void Fact::markAsserted() {
    asserted_ = true;
    ruleName_.clear();
    parentIds_.clear();
}

std::string Fact::key() const {
    // The separator cannot appear in records saved by KnowLink.
    return subject_ + '\x1f' + relation_ + '\x1f' + object_;
}

KnowledgeGraph::KnowledgeGraph() : nodes_(), facts_(), factKeys_(), nextId_(1) {}

void KnowledgeGraph::ensureNode(const std::string& name, bool isConcept) {
    for (std::vector<std::unique_ptr<KnowledgeItem> >::const_iterator it = nodes_.begin();
         it != nodes_.end(); ++it) {
        if ((*it)->name() == name) {
            return;
        }
    }

    if (isConcept) {
        nodes_.push_back(std::unique_ptr<KnowledgeItem>(new Concept(name)));
    } else {
        nodes_.push_back(std::unique_ptr<KnowledgeItem>(new Individual(name)));
    }
}

void KnowledgeGraph::addConcept(const std::string& name) {
    ensureNode(name, true);
}

void KnowledgeGraph::addIndividual(const std::string& name) {
    ensureNode(name, false);
}

bool KnowledgeGraph::addFact(const Fact& fact) {
    const std::string key = fact.key();
    if (factKeys_.find(key) != factKeys_.end()) {
        if (fact.isAsserted()) {
            for (std::vector<Fact>::iterator it = facts_.begin(); it != facts_.end(); ++it) {
                if (it->key() == key && !it->isAsserted()) {
                    it->markAsserted();
                    break;
                }
            }
        }
        return false;
    }

    const bool isTaxonomy = fact.relation() == "is-a";
    ensureNode(fact.subject(), isTaxonomy);
    ensureNode(fact.object(), isTaxonomy);

    Fact stored = fact;
    stored.setId(nextId_++);
    facts_.push_back(stored);
    factKeys_.insert(key);
    return true;
}

const std::vector<Fact>& KnowledgeGraph::facts() const {
    return facts_;
}

const Fact* KnowledgeGraph::findFact(const std::string& subject,
                                    const std::string& relation,
                                    const std::string& object) const {
    const std::string key = subject + '\x1f' + relation + '\x1f' + object;
    if (factKeys_.find(key) == factKeys_.end()) {
        return 0;
    }
    for (std::vector<Fact>::const_iterator it = facts_.begin(); it != facts_.end(); ++it) {
        if (it->key() == key) {
            return &(*it);
        }
    }
    return 0;
}

const Fact* KnowledgeGraph::factById(FactId id) const {
    for (std::vector<Fact>::const_iterator it = facts_.begin(); it != facts_.end(); ++it) {
        if (it->id() == id) {
            return &(*it);
        }
    }
    return 0;
}

bool KnowledgeGraph::saveAsserted(const std::string& path) const {
    std::ofstream output(path.c_str());
    if (!output) {
        return false;
    }

    // Inferences are reproducible from the asserted source facts and rules.
    for (std::vector<Fact>::const_iterator it = facts_.begin(); it != facts_.end(); ++it) {
        if (it->isAsserted()) {
            output << it->subject() << '|' << it->relation() << '|'
                   << it->object() << '\n';
        }
    }
    return static_cast<bool>(output);
}

bool KnowledgeGraph::loadAsserted(const std::string& path,
                                 unsigned int& loadedCount) {
    loadedCount = 0;
    std::ifstream input(path.c_str());
    if (!input) {
        return false;
    }

    std::string line;
    while (std::getline(input, line)) {
        if (line.empty()) {
            continue;
        }

        std::stringstream row(line);
        std::string subject;
        std::string relation;
        std::string object;
        std::string extra;
        if (!std::getline(row, subject, '|') ||
            !std::getline(row, relation, '|') ||
            !std::getline(row, object, '|') ||
            std::getline(row, extra, '|') ||
            subject.empty() || relation.empty() || object.empty()) {
            continue;
        }

        if (addFact(Fact(subject, relation, object))) {
            ++loadedCount;
        }
    }
    return true;
}

Rule::~Rule() {}

const char* TransitiveRule::name() const {
    return "TransitiveRule";
}

std::vector<Fact> TransitiveRule::apply(const KnowledgeGraph& graph) const {
    std::vector<Fact> results;
    const std::vector<Fact>& all = graph.facts();
    for (std::vector<Fact>::const_iterator first = all.begin(); first != all.end(); ++first) {
        if (first->relation() != "is-a") {
            continue;
        }
        for (std::vector<Fact>::const_iterator second = all.begin(); second != all.end(); ++second) {
            if (second->relation() == "is-a" &&
                first->object() == second->subject()) {
                std::vector<FactId> parents;
                parents.push_back(first->id());
                parents.push_back(second->id());
                results.push_back(Fact(first->subject(), "is-a", second->object(),
                                       false, name(), parents));
            }
        }
    }
    return results;
}

const char* InheritanceRule::name() const {
    return "InheritanceRule";
}

std::vector<Fact> InheritanceRule::apply(const KnowledgeGraph& graph) const {
    std::vector<Fact> results;
    const std::vector<Fact>& all = graph.facts();
    for (std::vector<Fact>::const_iterator kind = all.begin(); kind != all.end(); ++kind) {
        if (kind->relation() != "is-a") {
            continue;
        }
        for (std::vector<Fact>::const_iterator property = all.begin();
             property != all.end(); ++property) {
            if (property->relation() == "has-property" &&
                kind->object() == property->subject()) {
                std::vector<FactId> parents;
                parents.push_back(kind->id());
                parents.push_back(property->id());
                results.push_back(Fact(kind->subject(), "has-property",
                                       property->object(), false, name(), parents));
            }
        }
    }
    return results;
}

const char* InverseRule::name() const {
    return "InverseRule";
}

std::vector<Fact> InverseRule::apply(const KnowledgeGraph& graph) const {
    std::vector<Fact> results;
    const std::vector<Fact>& all = graph.facts();
    for (std::vector<Fact>::const_iterator fact = all.begin(); fact != all.end(); ++fact) {
        std::string inverseRelation;
        if (fact->relation() == "parent-of") {
            inverseRelation = "child-of";
        } else if (fact->relation() == "child-of") {
            inverseRelation = "parent-of";
        } else {
            continue;
        }

        std::vector<FactId> parents;
        parents.push_back(fact->id());
        results.push_back(Fact(fact->object(), inverseRelation, fact->subject(),
                               false, name(), parents));
    }
    return results;
}

InferenceEngine::InferenceEngine() : rules_() {
    addRule(std::unique_ptr<Rule>(new TransitiveRule()));
    addRule(std::unique_ptr<Rule>(new InheritanceRule()));
    addRule(std::unique_ptr<Rule>(new InverseRule()));
}

void InferenceEngine::addRule(std::unique_ptr<Rule> rule) {
    if (rule.get() != 0) {
        rules_.push_back(std::unique_ptr<Rule>(rule.release()));
    }
}

unsigned int InferenceEngine::run(KnowledgeGraph& graph) const {
    unsigned int totalAdded = 0;
    unsigned int addedThisPass = 0;

    // Forward-chain until every rule produces only facts already in the graph.
    do {
        addedThisPass = 0;
        for (std::vector<std::unique_ptr<Rule> >::const_iterator rule = rules_.begin();
             rule != rules_.end(); ++rule) {
            const std::vector<Fact> candidates = (*rule)->apply(graph);
            for (std::vector<Fact>::const_iterator fact = candidates.begin();
                 fact != candidates.end(); ++fact) {
                if (graph.addFact(*fact)) {
                    ++addedThisPass;
                }
            }
        }
        totalAdded += addedThisPass;
    } while (addedThisPass != 0);

    return totalAdded;
}

Explanation::Explanation(const KnowledgeGraph& graph) : graph_(graph) {}

void Explanation::print(const Fact& fact, std::ostream& output) const {
    std::unordered_set<FactId> printed;
    printStep(fact, 0, printed, output);
}

void Explanation::printStep(const Fact& fact, unsigned int depth,
                            std::unordered_set<FactId>& printed,
                            std::ostream& output) const {
    if (printed.find(fact.id()) != printed.end()) {
        return;
    }

    // Print supporting facts before the conclusion so the derivation reads
    // from its asserted premises toward the queried fact.
    const std::vector<FactId>& parents = fact.parentIds();
    for (std::vector<FactId>::const_iterator parentId = parents.begin();
         parentId != parents.end(); ++parentId) {
        const Fact* parent = graph_.factById(*parentId);
        if (parent != 0) {
            printStep(*parent, depth + 1, printed, output);
        }
    }

    printed.insert(fact.id());
    for (unsigned int i = 0; i < depth; ++i) {
        output << "  ";
    }
    output << fact.subject() << ' ' << fact.relation() << ' ' << fact.object();
    if (fact.isAsserted()) {
        output << " [Asserted]";
    } else {
        output << " [Inferred via " << fact.ruleName() << ']';
    }
    output << '\n';
}