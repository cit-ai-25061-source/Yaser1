#ifndef KNOWLINK_COMBINED_H
#define KNOWLINK_COMBINED_H

#include <iostream>
#include <memory>
#include <string>
#include <unordered_set>
#include <vector>

// A named entity in the knowledge base. The virtual interface makes the
// Concept / Individual distinction available through a base-class pointer.
class KnowledgeItem {
public:
    explicit KnowledgeItem(const std::string& name);
    virtual ~KnowledgeItem();

    const std::string& name() const;
    virtual const char* kind() const = 0;

private:
    std::string name_;
};

class Concept : public KnowledgeItem {
public:
    explicit Concept(const std::string& name);
    const char* kind() const override;
};

class Individual : public KnowledgeItem {
public:
    explicit Individual(const std::string& name);
    const char* kind() const override;
};

typedef unsigned long long FactId;

// A directed relationship triple plus its assertion / inference provenance.
class Fact {
public:
    Fact(const std::string& subject, const std::string& relation,
         const std::string& object);
    Fact(const std::string& subject, const std::string& relation,
         const std::string& object, bool asserted,
         const std::string& ruleName, const std::vector<FactId>& parentIds);

    const std::string& subject() const;
    const std::string& relation() const;
    const std::string& object() const;
    FactId id() const;
    bool isAsserted() const;
    const std::string& ruleName() const;
    const std::vector<FactId>& parentIds() const;

    void setId(FactId id);
    void markAsserted();
    std::string key() const;

private:
    std::string subject_;
    std::string relation_;
    std::string object_;
    FactId id_;
    bool asserted_;
    std::string ruleName_;
    std::vector<FactId> parentIds_;
};

class KnowledgeGraph {
public:
    KnowledgeGraph();

    // Returns true only when a new triple was inserted. If an asserted fact
    // matches an existing inferred triple, its status is promoted to asserted.
    bool addFact(const Fact& fact);
    void addConcept(const std::string& name);
    void addIndividual(const std::string& name);

    const std::vector<Fact>& facts() const;
    const Fact* findFact(const std::string& subject,
                         const std::string& relation,
                         const std::string& object) const;
    const Fact* factById(FactId id) const;

    bool saveAsserted(const std::string& path) const;
    bool loadAsserted(const std::string& path, unsigned int& loadedCount);

private:
    std::vector<std::unique_ptr<KnowledgeItem> > nodes_;
    std::vector<Fact> facts_;
    std::unordered_set<std::string> factKeys_;
    FactId nextId_;

    void ensureNode(const std::string& name, bool isConcept);
};

// Rules are intentionally polymorphic: the engine applies every concrete
// rule through this interface without knowing its implementation.
class Rule {
public:
    virtual ~Rule();
    virtual std::vector<Fact> apply(const KnowledgeGraph& graph) const = 0;
    virtual const char* name() const = 0;
};

class TransitiveRule : public Rule {
public:
    std::vector<Fact> apply(const KnowledgeGraph& graph) const override;
    const char* name() const override;
};

class InheritanceRule : public Rule {
public:
    std::vector<Fact> apply(const KnowledgeGraph& graph) const override;
    const char* name() const override;
};

class InverseRule : public Rule {
public:
    std::vector<Fact> apply(const KnowledgeGraph& graph) const override;
    const char* name() const override;
};

class InferenceEngine {
public:
    InferenceEngine();
    void addRule(std::unique_ptr<Rule> rule);
    unsigned int run(KnowledgeGraph& graph) const;

private:
    std::vector<std::unique_ptr<Rule> > rules_;
};

class Explanation {
public:
    explicit Explanation(const KnowledgeGraph& graph);
    void print(const Fact& fact, std::ostream& output) const;

private:
    const KnowledgeGraph& graph_;
    void printStep(const Fact& fact, unsigned int depth,
                   std::unordered_set<FactId>& printed,
                   std::ostream& output) const;
};

#endif