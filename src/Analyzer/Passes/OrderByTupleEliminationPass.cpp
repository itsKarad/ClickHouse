#include <Analyzer/Passes/OrderByTupleEliminationPass.h>

#include <Analyzer/InDepthQueryTreeVisitor.h>
#include <Analyzer/FunctionNode.h>
#include <Analyzer/Passes/OptimizeKeyExpressionsUtils.h>
#include <Analyzer/QueryNode.h>
#include <Analyzer/SortNode.h>
#include <Columns/IColumn.h>
#include <Common/checkStackSize.h>
#include <Core/Settings.h>

namespace DB
{
namespace Setting
{
    extern const SettingsBool use_with_fill_by_sorting_prefix;
}

namespace
{

class OrderByTupleEliminationVisitor : public InDepthQueryTreeVisitorWithContext<OrderByTupleEliminationVisitor>
{
public:
    using Base = InDepthQueryTreeVisitorWithContext<OrderByTupleEliminationVisitor>;
    using Base::Base;

    void enterImpl(QueryTreeNodePtr & node)
    {
        auto * query_node = node->as<QueryNode>();
        if (!query_node || !query_node->hasOrderBy())
            return;

        const auto group_by_keys = getGroupByKeys(*query_node);

        auto & order_by = query_node->getOrderBy().getNodes();
        bool in_fill_prefix = getSettings()[Setting::use_with_fill_by_sorting_prefix]
            && std::ranges::any_of(order_by, [](const QueryTreeNodePtr & key) { return key->as<SortNode &>().withFill(); });
        QueryTreeNodes result_nodes;

        const auto append_key = [&](const auto & self, const QueryTreeNodePtr & sort_node, bool nested) -> void
        {
            auto & sort_node_typed = sort_node->as<SortNode &>();
            auto * function_expression = sort_node_typed.getExpression()->as<FunctionNode>();
            /// Splitting a key would read its arguments, which do not exist after aggregation.
            /// A tuple key applies its collator only to the elements that support collation, a split key would apply it to each.
            if (sort_node_typed.withFill() || !function_expression || function_expression->getFunctionName() != "tuple"
                || isGroupByKeyAfterAggregation(sort_node_typed.getExpression(), group_by_keys)
                || (sort_node_typed.getCollator()
                    && !std::ranges::all_of(function_expression->getArguments().getNodes(), [](const QueryTreeNodePtr & argument)
                        { return argument->getResultType()->createColumn()->isCollationSupported(); })))
            {
                result_nodes.push_back(sort_node);
                return;
            }

            if (nested)
            {
                checkStackSize();
                /// `WITH FILL` copies only prefix keys. Keep a selected inner tuple alongside its elements.
                if (std::ranges::any_of(query_node->getProjection().getNodes(), [&](const QueryTreeNodePtr & column)
                    { return column->isEqualLocal(*function_expression, {.compare_aliases = false}); }))
                    result_nodes.push_back(sort_node);
            }

            auto & tuple_arguments_nodes = function_expression->getArguments().getNodes();
            for (auto & argument_node : tuple_arguments_nodes)
            {
                auto result_sort_node = std::make_shared<SortNode>(argument_node,
                    sort_node_typed.getSortDirection(),
                    sort_node_typed.getNullsSortDirection(),
                    sort_node_typed.getCollator());
                if (in_fill_prefix)
                    self(self, result_sort_node, true);
                else
                    result_nodes.push_back(std::move(result_sort_node));
            }
        };

        for (const auto & sort_node : order_by)
        {
            if (sort_node->as<SortNode &>().withFill())
                in_fill_prefix = false;
            append_key(append_key, sort_node, false);
        }

        order_by = std::move(result_nodes);
    }
};

}

void OrderByTupleEliminationPass::run(QueryTreeNodePtr & query_tree_node, ContextPtr context)
{
    OrderByTupleEliminationVisitor visitor(std::move(context));
    visitor.visit(query_tree_node);
}

}
