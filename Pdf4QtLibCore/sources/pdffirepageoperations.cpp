// MIT License
//
// Copyright (c) 2026 PDF Fire contributors
//
// Permission is hereby granted, free of charge, to any person obtaining a copy
// of this software and associated documentation files (the "Software"), to deal
// in the Software without restriction, including without limitation the rights
// to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
// copies of the Software, and to permit persons to whom the Software is
// furnished to do so, subject to the following conditions:
//
// The above copyright notice and this permission notice shall be included in all
// copies or substantial portions of the Software.
//
// THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
// IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
// FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
// AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
// LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
// OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
// SOFTWARE.

#include "pdffirepageoperations.h"
#include "pdfdocumentbuilder.h"
#include "pdfoptimizer.h"
#include "pdfexception.h"
#include "pdfoutline.h"

#include <functional>
#include <optional>
#include <set>

#include "pdfdbgheap.h"

namespace pdf
{

bool PDFPageOperations::normalizePages(const PDFDocument* document, std::vector<PDFInteger>& pages)
{
    std::sort(pages.begin(), pages.end());
    pages.erase(std::unique(pages.begin(), pages.end()), pages.end());

    const PDFInteger pageCount = PDFInteger(document->getCatalog()->getPageCount());
    return !pages.empty() && pages.front() >= 0 && pages.back() < pageCount;
}

namespace
{

/// Appends a blank page, which is complete: it has an (empty) content stream and
/// resources. A page without them is valid too, but it is reported as an error
/// when it is rendered, and the tools working with the page content expect them.
PDFObjectReference appendBlankPage(PDFDocumentBuilder& builder, QRectF mediaBox)
{
    const PDFObjectReference page = builder.appendPage(mediaBox);
    const PDFObjectReference contents = builder.addObject(PDFObject::createStream(PDFStream(PDFDictionaryBuilder(), QByteArray())));

    PDFObjectFactory factory;
    factory.beginDictionary();
    factory.beginDictionaryItem("Contents");
    factory << contents;
    factory.endDictionaryItem();
    factory.beginDictionaryItem("Resources");
    factory.beginDictionary();
    factory.endDictionary();
    factory.endDictionaryItem();
    factory.endDictionary();
    builder.mergeTo(page, factory.takeObject());

    return page;
}

}   // namespace

PDFDocument PDFPageOperations::createBlankDocument(QSizeF pageSize)
{
    PDFDocumentBuilder builder;
    appendBlankPage(builder, QRectF(QPointF(0, 0), pageSize));
    return builder.build();
}

PDFOperationResult PDFPageOperations::insertBlankPage(const PDFDocument* document, PDFInteger position, QRectF mediaBox, PDFDocument* result)
{
    Q_ASSERT(document);
    Q_ASSERT(result);

    const PDFInteger pageCount = PDFInteger(document->getCatalog()->getPageCount());
    if (position < 0 || position > pageCount || !mediaBox.isValid())
    {
        return PDFTranslationContext::tr("Invalid position of the new page.");
    }

    try
    {
        PDFDocumentBuilder builder(document);
        builder.flattenPageTree();

        // The new page is appended as the last one, then it is moved to its position
        const PDFObjectReference newPage = appendBlankPage(builder, mediaBox);
        std::vector<PDFObjectReference> pages = builder.getPages();
        pages.pop_back();
        pages.insert(std::next(pages.begin(), position), newPage);
        builder.setPages(pages);

        *result = builder.build();
    }
    catch (const PDFException& exception)
    {
        return exception.getMessage();
    }

    return true;
}

void PDFPageOperations::removeOtherPages(PDFDocumentBuilder& builder, const std::vector<PDFObjectReference>& keptPages)
{
    const PDFObjectStorage* storage = builder.getStorage();
    const std::set<PDFObjectReference> keptPageSet(keptPages.cbegin(), keptPages.cend());

    auto addAnnotations = [storage](PDFObjectReference page, std::set<PDFObjectReference>& annotations)
    {
        if (const PDFDictionary* dictionary = storage->getDictionaryFromObject(storage->getObjectByReference(page)))
        {
            const std::vector<PDFObjectReference> references = PDFDocumentDataLoaderDecorator(storage).readReferenceArrayFromDictionary(dictionary, "Annots");
            annotations.insert(references.cbegin(), references.cend());
        }
    };

    // Find the other pages
    std::set<PDFObjectReference> removedPages;
    const PDFObjectStorage::PDFObjects& objects = storage->getObjects();
    for (size_t i = 0; i < objects.size(); ++i)
    {
        const PDFObject& object = objects[i].object;
        if (!object.isDictionary())
        {
            continue;
        }

        const PDFObjectReference reference(PDFInteger(i), objects[i].generation);
        const PDFObject& type = storage->getObject(object.getDictionary()->get("Type"));
        if (type.isName() && type.getString() == "Page" && !keptPageSet.count(reference))
        {
            removedPages.insert(reference);
        }
    }

    if (removedPages.empty())
    {
        return;
    }

    // Alternative texts of the structure elements repeat the text of the page
    std::vector<std::pair<PDFObjectReference, PDFObject>> changedObjects;
    for (size_t i = 0; i < objects.size(); ++i)
    {
        const PDFObject& object = objects[i].object;
        if (!object.isDictionary())
        {
            continue;
        }

        const PDFDictionary* dictionary = object.getDictionary();
        const PDFObject& page = dictionary->get("Pg");
        if (page.isReference() && dictionary->hasKey("S") && removedPages.count(page.getReference()))
        {
            PDFDictionaryBuilder element(*dictionary);
            for (const char* key : { "Alt", "ActualText", "E", "T" })
            {
                element.removeEntry(key);
            }
            changedObjects.emplace_back(PDFObjectReference(PDFInteger(i), objects[i].generation), PDFObject::createDictionary(qMove(element)));
        }
    }

    // The annotations, which are only on the removed pages
    std::set<PDFObjectReference> keptAnnotations;
    std::set<PDFObjectReference> removedObjects;
    for (const PDFObjectReference& page : keptPages)
    {
        addAnnotations(page, keptAnnotations);
    }
    for (const PDFObjectReference& page : removedPages)
    {
        addAnnotations(page, removedObjects);
    }
    for (const PDFObjectReference& annotation : keptAnnotations)
    {
        removedObjects.erase(annotation);
    }

    for (auto& [reference, object] : changedObjects)
    {
        builder.setObject(reference, qMove(object));
    }
    for (const PDFObjectReference& page : removedPages)
    {
        builder.setObject(page, PDFObject());
    }

    // The fields of the form are found from the form too, not only from the pages
    // (these are copies, because the objects are replaced below)
    const PDFObject catalogObject = builder.getObjectByReference(builder.getCatalogReference());
    const PDFDictionary* catalog = catalogObject.isDictionary() ? catalogObject.getDictionary() : nullptr;
    const PDFObject formObject = catalog ? catalog->get("AcroForm") : PDFObject();
    const PDFObject dereferencedFormObject = builder.getObject(formObject);
    if (dereferencedFormObject.isDictionary())
    {
        const PDFDictionary* form = dereferencedFormObject.getDictionary();
        bool isFormChanged = false;

        // Removes the removed fields from an array of fields. A field, which has lost all its
        // kids, is removed too (the value filled in is stored in it).
        constexpr int MAXIMAL_FIELD_DEPTH = 128;
        std::set<PDFObjectReference> visitedFields;
        std::function<PDFObject(const PDFObject&, int)> filterFields = [&](const PDFObject& fields, int depth) -> PDFObject
        {
            const PDFObject& array = builder.getObject(fields);
            PDFArrayBuilder filteredFields;
            if (!array.isArray())
            {
                return PDFObject::createArray(qMove(filteredFields));
            }

            const PDFObject arrayObject = array;
            for (const PDFObject& field : *arrayObject.getArray())
            {
                if (field.isReference())
                {
                    const PDFObjectReference reference = field.getReference();
                    if (removedObjects.count(reference))
                    {
                        isFormChanged = true;
                        continue;
                    }

                    const PDFObject fieldObject = builder.getObjectByReference(reference);
                    if (depth < MAXIMAL_FIELD_DEPTH && fieldObject.isDictionary() && visitedFields.insert(reference).second)
                    {
                        const PDFObject& kids = builder.getObject(fieldObject.getDictionary()->get("Kids"));
                        const size_t kidCount = kids.isArray() ? kids.getArray()->getCount() : 0;
                        if (kidCount > 0)
                        {
                            PDFObject filteredKids = filterFields(kids, depth + 1);
                            if (filteredKids.getArray()->isEmpty())
                            {
                                removedObjects.insert(reference);
                                continue;
                            }

                            if (filteredKids.getArray()->getCount() != kidCount)
                            {
                                PDFDictionaryBuilder changedField(*fieldObject.getDictionary());
                                changedField.setEntry(PDFInplaceOrMemoryString("Kids"), qMove(filteredKids));
                                builder.setObject(reference, PDFObject::createDictionary(qMove(changedField)));
                            }
                        }
                    }
                }
                filteredFields.appendItem(field);
            }
            return PDFObject::createArray(qMove(filteredFields));
        };

        PDFObject fields = filterFields(form->get("Fields"), 0);
        if (isFormChanged)
        {
            PDFDictionaryBuilder changedForm(*form);
            changedForm.setEntry(PDFInplaceOrMemoryString("Fields"), qMove(fields));

            // The calculation order lists the fields too, and XFA repeats the whole form with
            // the values of all its fields
            const PDFObject& calculationOrder = builder.getObject(changedForm.get("CO"));
            if (calculationOrder.isArray())
            {
                PDFArrayBuilder filteredOrder;
                for (const PDFObject& field : *calculationOrder.getArray())
                {
                    if (!field.isReference() || !removedObjects.count(field.getReference()))
                    {
                        filteredOrder.appendItem(field);
                    }
                }
                changedForm.setEntry(PDFInplaceOrMemoryString("CO"), PDFObject::createArray(qMove(filteredOrder)));
            }
            changedForm.removeEntry("XFA");

            PDFObject changedFormObject = PDFObject::createDictionary(qMove(changedForm));
            if (formObject.isReference())
            {
                builder.setObject(formObject.getReference(), qMove(changedFormObject));
            }
            else
            {
                PDFDictionaryBuilder changedCatalog(*catalog);
                changedCatalog.setEntry(PDFInplaceOrMemoryString("AcroForm"), qMove(changedFormObject));
                builder.setObject(builder.getCatalogReference(), PDFObject::createDictionary(qMove(changedCatalog)));
            }
        }
    }

    for (const PDFObjectReference& reference : removedObjects)
    {
        builder.setObject(reference, PDFObject());
    }
}

PDFOperationResult PDFPageOperations::deletePages(const PDFDocument* document, std::vector<PDFInteger> pages, PDFDocument* result)
{
    Q_ASSERT(document);
    Q_ASSERT(result);

    if (!normalizePages(document, pages))
    {
        return PDFTranslationContext::tr("Invalid pages.");
    }

    if (pages.size() >= document->getCatalog()->getPageCount())
    {
        return PDFTranslationContext::tr("All pages cannot be deleted, a document must have at least one page.");
    }

    try
    {
        PDFDocumentBuilder builder(document);
        builder.flattenPageTree();

        std::vector<PDFObjectReference> pageReferences = builder.getPages();

        for (auto it = pages.crbegin(); it != pages.crend(); ++it)
        {
            pageReferences.erase(std::next(pageReferences.begin(), *it));
        }
        builder.setPages(pageReferences);

        // A page taken out of the page tree is not displayed, but it is still in the
        // document - its object is referenced by the outline, by the annotations, by the
        // structure tree..., so it would be written into the saved file with its whole
        // content. The object of the page is therefore replaced by a null object, the
        // references to it then refer to nothing, and its content (which is not shared
        // with another page) becomes unused and is removed.
        removeOtherPages(builder, pageReferences);

        const PDFDocument documentWithoutPages = builder.build();

        // The unused objects are replaced by null objects, the numbers of the others stay
        PDFOptimizer optimizer(PDFOptimizer::RemoveUnusedObjects, nullptr);
        optimizer.setDocument(&documentWithoutPages);
        optimizer.optimize();

        PDFDocumentBuilder finalBuilder(optimizer.getStorage(), documentWithoutPages.getInfo()->version);
        *result = finalBuilder.build();
    }
    catch (const PDFException& exception)
    {
        return exception.getMessage();
    }

    return true;
}

PDFOperationResult PDFPageOperations::extractPages(const PDFDocument* document, std::vector<PDFInteger> pages, PDFDocument* result)
{
    Q_ASSERT(document);
    Q_ASSERT(result);

    if (!normalizePages(document, pages))
    {
        return PDFTranslationContext::tr("Invalid pages.");
    }

    const PDFInteger pageCount = PDFInteger(document->getCatalog()->getPageCount());
    if (PDFInteger(pages.size()) == pageCount)
    {
        *result = *document;
        return true;
    }

    std::vector<PDFInteger> deletedPages;
    for (PDFInteger i = 0; i < pageCount; ++i)
    {
        if (!std::binary_search(pages.cbegin(), pages.cend(), i))
        {
            deletedPages.push_back(i);
        }
    }

    return deletePages(document, qMove(deletedPages), result);
}

PDFOperationResult PDFPageOperations::rotatePages(const PDFDocument* document, std::vector<PDFInteger> pages, bool right, PDFDocument* result)
{
    Q_ASSERT(document);
    Q_ASSERT(result);

    if (!normalizePages(document, pages))
    {
        return PDFTranslationContext::tr("Invalid pages.");
    }

    try
    {
        PDFDocumentBuilder builder(document);

        for (const PDFInteger pageIndex : pages)
        {
            const PDFPage* page = document->getCatalog()->getPage(pageIndex);
            const PageRotation rotation = right ? getPageRotationRotatedRight(page->getPageRotation())
                                                : getPageRotationRotatedLeft(page->getPageRotation());
            builder.setPageRotation(page->getPageReference(), rotation);
        }

        *result = builder.build();
    }
    catch (const PDFException& exception)
    {
        return exception.getMessage();
    }

    return true;
}

PDFOperationResult PDFPageOperations::movePages(const PDFDocument* document, std::vector<PDFInteger> pages, bool towardsEnd, PDFDocument* result)
{
    Q_ASSERT(document);
    Q_ASSERT(result);

    if (!normalizePages(document, pages))
    {
        return PDFTranslationContext::tr("Invalid pages.");
    }

    try
    {
        PDFDocumentBuilder builder(document);
        builder.flattenPageTree();

        std::vector<PDFObjectReference> pageReferences = builder.getPages();
        const PDFInteger pageCount = PDFInteger(pageReferences.size());
        std::vector<bool> isMoved(pageReferences.size(), false);
        for (const PDFInteger pageIndex : pages)
        {
            isMoved[pageIndex] = true;
        }

        // Each moved page is swapped with its neighbour, if the neighbour is not moved
        // too - a block of pages at the very start (or end) therefore stays where it is.
        if (towardsEnd)
        {
            for (PDFInteger i = pageCount - 2; i >= 0; --i)
            {
                if (isMoved[i] && !isMoved[i + 1])
                {
                    std::swap(pageReferences[i], pageReferences[i + 1]);
                    isMoved[i] = false;
                    isMoved[i + 1] = true;
                }
            }
        }
        else
        {
            for (PDFInteger i = 1; i < pageCount; ++i)
            {
                if (isMoved[i] && !isMoved[i - 1])
                {
                    std::swap(pageReferences[i], pageReferences[i - 1]);
                    isMoved[i] = false;
                    isMoved[i - 1] = true;
                }
            }
        }

        builder.setPages(pageReferences);
        *result = builder.build();
    }
    catch (const PDFException& exception)
    {
        return exception.getMessage();
    }

    return true;
}

namespace
{

/// Returns the destination of the bookmark (a named one is looked up), or nothing
std::optional<PDFDestination> getOutlineDestination(const PDFDocument* document, const PDFOutlineItem* item)
{
    const PDFActionGoTo* action = dynamic_cast<const PDFActionGoTo*>(item->getAction());
    if (!action)
    {
        return std::nullopt;
    }

    const PDFDestination& destination = action->getDestination();
    if (destination.isNamedDestination())
    {
        if (const PDFDestination* namedDestination = document->getCatalog()->getNamedDestination(destination.getName()))
        {
            return *namedDestination;
        }
        return std::nullopt;
    }
    return destination;
}

/// PDF Fire: the bookmarks of the inserted document are moved to its copied pages.
/// A bookmark, which leads to a page, gets the copied page (a named destination is
/// replaced by the destination it names - the names of the inserted document are
/// not copied); a bookmark leading nowhere in the copied pages loses its action.
void remapOutline(const PDFDocument* insertedDocument, PDFOutlineItem* item, const std::map<PDFObjectReference, PDFObjectReference>& pageMapping)
{
    if (item->getAction() && item->getAction()->getType() == ActionType::GoTo)
    {
        std::optional<PDFDestination> destination = getOutlineDestination(insertedDocument, item);
        auto it = destination ? pageMapping.find(destination->getPageReference()) : pageMapping.cend();
        if (it != pageMapping.cend())
        {
            destination->setPageReference(it->second);
            item->setAction(PDFActionPtr(new PDFActionGoTo(*destination, PDFDestination())));
        }
        else
        {
            item->setAction(PDFActionPtr());
        }
    }
    else if (item->getAction() && item->getAction()->getType() != ActionType::URI)
    {
        // Only the links to the pages and to the web are kept, a script or a
        // command of the inserted document is not carried into this one
        item->setAction(PDFActionPtr());
    }

    for (size_t i = 0; i < item->getChildCount(); ++i)
    {
        remapOutline(insertedDocument, item->getChildPtr(i).data(), pageMapping);
    }
}

}   // namespace

PDFOperationResult PDFPageOperations::insertDocument(const PDFDocument* document, const PDFDocument* insertedDocument, PDFInteger position, PDFDocument* result, QString title)
{
    Q_ASSERT(document);
    Q_ASSERT(insertedDocument);
    Q_ASSERT(result);

    const PDFInteger pageCount = PDFInteger(document->getCatalog()->getPageCount());
    if (position < 0 || position > pageCount)
    {
        return PDFTranslationContext::tr("Invalid position of the inserted pages.");
    }

    if (insertedDocument->getCatalog()->getPageCount() == 0)
    {
        return PDFTranslationContext::tr("Inserted document has no pages.");
    }

    try
    {
        PDFDocumentBuilder builder(document);
        builder.flattenPageTree();
        std::vector<PDFObjectReference> pageReferences = builder.getPages();

        PDFDocumentBuilder insertedBuilder(insertedDocument);
        insertedBuilder.flattenPageTree();
        std::vector<PDFObjectReference> objectsToCopy = insertedBuilder.getPages();
        const size_t insertedPageCount = objectsToCopy.size();

        // The interactive form of the inserted document is copied together with
        // its pages, otherwise the form fields on them would stop working.
        const PDFObject insertedFormObject = insertedDocument->getCatalog()->getFormObject();
        const bool hasInsertedForm = !insertedBuilder.getObject(insertedFormObject).isNull();
        if (hasInsertedForm)
        {
            objectsToCopy.push_back(insertedFormObject.isReference() ? insertedFormObject.getReference() : insertedBuilder.addObject(insertedFormObject));
        }

        std::vector<PDFObjectReference> copiedReferences = PDFDocumentBuilder::createReferencesFromObjects(
                    builder.copyFrom(PDFDocumentBuilder::createObjectsFromReferences(objectsToCopy), *insertedBuilder.getStorage(), true));

        if (hasInsertedForm)
        {
            const PDFObjectReference copiedFormReference = copiedReferences.back();
            copiedReferences.pop_back();

            // The forms are merged into a new object - the arrays of their fields are concatenated
            const PDFObjectReference mergedFormReference = builder.addObject(PDFObject());
            builder.appendTo(mergedFormReference, builder.getObject(document->getCatalog()->getFormObject()));
            builder.appendTo(mergedFormReference, builder.getObjectByReference(copiedFormReference));
            builder.setCatalogAcroForm(mergedFormReference);
        }

        Q_ASSERT(copiedReferences.size() == insertedPageCount);
        pageReferences.insert(std::next(pageReferences.begin(), position), copiedReferences.cbegin(), copiedReferences.cend());
        builder.setPages(pageReferences);

        // The copied pages still refer to the page tree of their former document
        builder.flattenPageTree();

        // PDF Fire: the bookmarks of the inserted document are kept
        QSharedPointer<PDFOutlineItem> insertedOutline = insertedDocument->getCatalog()->getOutlineRootPtr();
        if (insertedOutline && insertedOutline->getChildCount() > 0)
        {
            std::map<PDFObjectReference, PDFObjectReference> pageMapping;
            for (size_t i = 0; i < std::min(insertedPageCount, insertedDocument->getCatalog()->getPageCount()); ++i)
            {
                pageMapping[insertedDocument->getCatalog()->getPage(i)->getPageReference()] = copiedReferences[i];
            }

            QSharedPointer<PDFOutlineItem> insertedItem = insertedOutline->clone();
            remapOutline(insertedDocument, insertedItem.data(), pageMapping);

            if (title.isEmpty())
            {
                title = insertedDocument->getInfo()->title.trimmed();
            }
            if (title.isEmpty())
            {
                title = PDFTranslationContext::tr("Inserted pages");
            }
            insertedItem->setTitle(title);
            insertedItem->setAction(PDFActionPtr(new PDFActionGoTo(PDFDestination::createFit(copiedReferences.front()), PDFDestination())));

            // The new bookmark is put before the first bookmark of the document, which
            // leads to a page after the inserted ones
            QSharedPointer<PDFOutlineItem> root = document->getCatalog()->getOutlineRootPtr();
            root = root ? root->clone() : QSharedPointer<PDFOutlineItem>(new PDFOutlineItem());

            std::vector<PDFObjectReference> originalPages;
            for (size_t i = 0; i < document->getCatalog()->getPageCount(); ++i)
            {
                originalPages.push_back(document->getCatalog()->getPage(i)->getPageReference());
            }
            size_t insertIndex = root->getChildCount();
            for (size_t i = 0; i < root->getChildCount(); ++i)
            {
                std::optional<PDFDestination> destination = getOutlineDestination(document, root->getChild(i));
                if (!destination)
                {
                    continue;
                }

                PDFInteger pageIndex = -1;
                auto it = std::find(originalPages.cbegin(), originalPages.cend(), destination->getPageReference());
                if (it != originalPages.cend())
                {
                    pageIndex = PDFInteger(std::distance(originalPages.cbegin(), it));
                }
                if (pageIndex >= position)
                {
                    insertIndex = i;
                    break;
                }
            }

            root->insertChild(insertIndex, insertedItem);
            builder.setOutline(root.data());
        }

        *result = builder.build();
    }
    catch (const PDFException& exception)
    {
        return exception.getMessage();
    }

    return true;
}

}   // namespace pdf
